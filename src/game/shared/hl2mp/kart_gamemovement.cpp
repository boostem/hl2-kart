//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Client-predicted kart movement. See kart_gamemovement.h.
//
//=============================================================================//

#include "cbase.h"
#include "kart_gamemovement.h"
#include "kart_shareddefs.h"
#include "kart_boost_pad.h"
#include "in_buttons.h"
#include "movevars_shared.h"
#include "coordsize.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifndef CLIENT_DLL
extern ConVar kart_debug_server;
#endif

// The probes that keep the kart's body out of walls: boxes this far to each side of
// their middle, swept from the kart's centre to the middle and both corners of the
// nose and the tail. They start this far above the step height, so what the hull can
// step onto never stops the nose, and are this tall.
#define KART_PROBE_RADIUS		8.0f
#define KART_PROBE_LIFT			1.0f
#define KART_PROBE_HEIGHT		18.0f

// A surface less steep than this is ground or ceiling, not a wall.
#define KART_WALL_NORMAL_Z		0.7f

// Overlap (units) not worth moving the kart for, and the most that may be left when
// it has been pushed out. More left means that the kart doesn't fit where it is.
#define KART_CONTACT_SLOP		0.05f
#define KART_CONTACT_MAX_LEFT	1.0f

// The kart is pushed at most this many units per tick, on top of what it drives in
// one, so a kart that turns out of a gap it didn't fit in slides out instead of
// jumping.
#define KART_MAX_PUSH			8.0f

#define KART_MAX_CONTACTS		32
#define KART_PUSH_PASSES		4

//-----------------------------------------------------------------------------
// Purpose: Something the kart's body overlaps, seen from above.
//-----------------------------------------------------------------------------
struct KartContact_t
{
	Vector	vecNormal;		// unit, horizontal, away from what it touches
	float	flDepth;		// how far along the normal the kart has to move
};

// Most the direction of travel may be off the heading when a kart lands, in
// degrees. Any more is taken up at once.
#define KART_MAX_LANDING_SLIP	60.0f

// Below this horizontal speed (units per second) an airborne kart's direction
// of travel says nothing about its slip.
#define KART_MIN_SLIP_SPEED		50.0f

//-----------------------------------------------------------------------------
// Purpose: What a kart's move hits: what a player's does, less other karts. A
//			solid kart would stop this one dead, on the client at a place where the
//			other kart was a moment ago. The server bumps touching karts apart
//			instead (kart_contact.cpp).
//-----------------------------------------------------------------------------
class CTraceFilterKartMove : public CTraceFilterSimple
{
public:
	DECLARE_CLASS( CTraceFilterKartMove, CTraceFilterSimple );

	CTraceFilterKartMove( const IHandleEntity *pPassEntity, int nCollisionGroup ) : BaseClass( pPassEntity, nCollisionGroup ) {}

	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int nContentsMask )
	{
		if ( !BaseClass::ShouldHitEntity( pHandleEntity, nContentsMask ) )
			return false;

		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
		return !pEntity || !pEntity->IsPlayer() || !static_cast< CHL2MP_Player * >( pEntity )->IsInKart();
	}
};

//-----------------------------------------------------------------------------
// Purpose: What the wall probes hit: the same less loose physics props, which only
//			the hull can push around: the player's physics shadow is its size.
//-----------------------------------------------------------------------------
class CTraceFilterKartProbe : public CTraceFilterKartMove
{
public:
	DECLARE_CLASS( CTraceFilterKartProbe, CTraceFilterKartMove );

	CTraceFilterKartProbe( const IHandleEntity *pPassEntity, int nCollisionGroup ) : BaseClass( pPassEntity, nCollisionGroup ) {}

	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int nContentsMask )
	{
		if ( !BaseClass::ShouldHitEntity( pHandleEntity, nContentsMask ) )
			return false;

		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
		return !pEntity || pEntity->GetMoveType() != MOVETYPE_VPHYSICS;
	}
};

// Ground no steeper than this normal z always counts as road, like for a player on foot.
#define KART_ROAD_NORMAL_Z		0.7f

// On steeper ground (a bank) the direction of travel may not climb or drop faster than
// this, the sine of the slope at KART_ROAD_NORMAL_Z: along a bank, never straight up it.
#define KART_BANK_MAX_CLIMB		0.7142f

// How far below the hull's bottom the road under the kart's middle is looked for. The
// hull is a box, so on a slope it stands on an edge with the middle above the road: 78
// units for a corner on the steepest bank.
#define KART_ROAD_REACH			96.0f

// At a joint between two pieces of a bank the hull stands on an edge, whose normal can be
// anything. It is still on the road if it is within this many units of where the road
// under its middle holds it, on a road tilted at least KART_JOINT_NORMAL_Z (18 degrees).
#define KART_JOINT_SLACK		6.0f
#define KART_JOINT_NORMAL_Z		0.95f

// Units per second a kart has to move away from the ground to be off it.
#define KART_SEPARATION_SPEED	5.0f

// Units per second the road has to drop away at for a crest to throw the kart. Less is
// just a joint between two pieces of a curved road.
#define KART_CREST_MIN_LAUNCH	60.0f

// Climbing faster than this, a ramp that ends in a drop throws the kart at any speed.
#define KART_LIP_MIN_CLIMB		20.0f

CKartGameMovement::CKartGameMovement()
{
	m_vecKartDir.Init( 1.0f, 0.0f, 0.0f );
	m_flKartDirSpeed = 0.0f;
}

//-----------------------------------------------------------------------------
// Purpose: The base movement's hull traces, passing through other karts.
//-----------------------------------------------------------------------------
void CKartGameMovement::TracePlayerBBox( const Vector &start, const Vector &end, unsigned int fMask, int collisionGroup, trace_t &pm )
{
	if ( !ShouldKartMove() )
	{
		BaseClass::TracePlayerBBox( start, end, fMask, collisionGroup, pm );
		return;
	}

	CTraceFilterKartMove filter( player, collisionGroup );
	UTIL_TraceHull( start, end, GetPlayerMins(), GetPlayerMaxs(), fMask, &filter, &pm );
}

void CKartGameMovement::TryTouchGround( const Vector &start, const Vector &end, const Vector &mins, const Vector &maxs, unsigned int fMask, int collisionGroup, trace_t &pm )
{
	if ( !ShouldKartMove() )
	{
		BaseClass::TryTouchGround( start, end, mins, maxs, fMask, collisionGroup, pm );
		return;
	}

	CTraceFilterKartMove filter( player, collisionGroup );
	UTIL_TraceHull( start, end, mins, maxs, fMask, &filter, &pm );
}

CBaseHandle CKartGameMovement::TestPlayerPosition( const Vector &pos, int collisionGroup, trace_t &pm )
{
	if ( !ShouldKartMove() )
		return BaseClass::TestPlayerPosition( pos, collisionGroup, pm );

	TracePlayerBBox( pos, pos, PlayerSolidMask(), collisionGroup, pm );
	if ( ( pm.contents & PlayerSolidMask() ) && pm.m_pEnt )
		return pm.m_pEnt->GetRefEHandle();

	return INVALID_EHANDLE;
}

//-----------------------------------------------------------------------------
// Purpose: Horizontal unit vector for a kart heading.
//-----------------------------------------------------------------------------
Vector CKartGameMovement::KartForward( float flYaw )
{
	Vector vecForward;
	AngleVectors( QAngle( 0.0f, flYaw, 0.0f ), &vecForward );
	vecForward.z = 0.0f;
	VectorNormalize( vecForward );
	return vecForward;
}

//-----------------------------------------------------------------------------
// Purpose: The unit vector along a plane that is vecDir (unit, horizontal) seen
//			from above. Steering stays a plain heading on any slope.
//-----------------------------------------------------------------------------
Vector CKartGameMovement::KartAlongGround( const Vector &vecDir, const Vector &vecNormal )
{
	Vector vecAlong( vecDir.x, vecDir.y, -( vecNormal.x * vecDir.x + vecNormal.y * vecDir.y ) / vecNormal.z );
	VectorNormalize( vecAlong );
	return vecAlong;
}

//-----------------------------------------------------------------------------
// Purpose: The velocity on a road with this normal: flSpeed along it the way the
//			kart is going, plus a bump's slide of flSide (horizontal, positive
//			right) that follows the road up or down sideways.
//-----------------------------------------------------------------------------
Vector CKartGameMovement::KartRoadVelocity( const Vector &vecNormal, float flSpeed, float flSide ) const
{
	Vector vecVelocity = KartAlongGround( m_vecKartDir, vecNormal ) * flSpeed;

	const Vector vecSideDir( m_vecKartDir.y, -m_vecKartDir.x, 0.0f );
	vecVelocity += vecSideDir * flSide;
	vecVelocity.z -= ( vecNormal.x * vecSideDir.x + vecNormal.y * vecSideDir.y ) / vecNormal.z * flSide;
	return vecVelocity;
}

//-----------------------------------------------------------------------------
// Purpose: Whether the kart can drive on ground with this normal: always down to
//			KART_ROAD_NORMAL_Z, and on a bank down to kart_bank_normal while it
//			goes at least kart_bank_min_speed and not too steeply up or down it.
//-----------------------------------------------------------------------------
bool CKartGameMovement::KartIsRoad( const Vector &vecNormal ) const
{
	if ( vecNormal.z >= KART_ROAD_NORMAL_Z )
		return true;

	if ( vecNormal.z < MAX( kart_bank_normal.GetFloat(), 0.1f ) || fabs( m_flKartDirSpeed ) < kart_bank_min_speed.GetFloat() )
		return false;

	return fabs( KartAlongGround( m_vecKartDir, vecNormal ).z ) <= KART_BANK_MAX_CLIMB;
}

//-----------------------------------------------------------------------------
// Purpose: The road under the middle of a kart at vecOrigin: its normal and
//			height. The hull's own contact is no good for the slope: past the top
//			of a ramp its back edge still rests on the lip, as if on flat ground.
//			False with no road there.
//-----------------------------------------------------------------------------
bool CKartGameMovement::KartRoadUnder( const Vector &vecOrigin, Vector &vecNormal, float &flHeight ) const
{
	trace_t tr;
	CTraceFilterKartMove filter( player, COLLISION_GROUP_PLAYER_MOVEMENT );
	UTIL_TraceLine( vecOrigin + Vector( 0.0f, 0.0f, 8.0f ), vecOrigin - Vector( 0.0f, 0.0f, KART_ROAD_REACH ),
		const_cast< CKartGameMovement * >( this )->PlayerSolidMask(), &filter, &tr );

	if ( tr.fraction == 1.0f || tr.startsolid || !KartIsRoad( tr.plane.normal ) )
		return false;

	vecNormal = tr.plane.normal;
	flHeight = tr.endpos.z;
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Whether a kart at vecOrigin whose hull touches vecNormal below it is on
//			the road. If so vecNormal becomes the road's: at a joint in a bank the
//			hull touches an edge, and the road under the middle decides.
//-----------------------------------------------------------------------------
bool CKartGameMovement::KartOnRoad( const Vector &vecOrigin, Vector &vecNormal ) const
{
	if ( KartIsRoad( vecNormal ) )
		return true;

	Vector vecRoadNormal;
	float flHeight;
	if ( !KartRoadUnder( vecOrigin, vecRoadNormal, flHeight ) || vecRoadNormal.z > KART_JOINT_NORMAL_Z )
		return false;

	const float flHeld = KART_HULL_MAX.x * ( fabs( vecRoadNormal.x ) + fabs( vecRoadNormal.y ) ) / vecRoadNormal.z;
	if ( vecOrigin.z - flHeight > flHeld + KART_JOINT_SLACK )
		return false;

	vecNormal = vecRoadNormal;
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Kart movement only applies to a live, walking kart. Dead players
//			(observer / none), noclip and anything else keep the stock movement
//			so spectating, "kill" and sv_cheats noclip keep working in kart mode.
//-----------------------------------------------------------------------------
bool CKartGameMovement::ShouldKartMove( void ) const
{
	CHL2MP_Player *pKart = GetKartPlayer();
	if ( !pKart || !pKart->IsInKart() )
		return false;

	if ( player->pl.deadflag )
		return false;

	return player->GetMoveType() == MOVETYPE_WALK;
}

//-----------------------------------------------------------------------------
// Purpose: Entry point for one usercmd, on the server and in client prediction.
//-----------------------------------------------------------------------------
void CKartGameMovement::PlayerMove( void )
{
	if ( !ShouldKartMove() )
	{
		BaseClass::PlayerMove();
		return;
	}

	KartPlayerMove();
}

//-----------------------------------------------------------------------------
// Purpose: Kart replacement for CGameMovement::PlayerMove(). Deliberately not
//			called: CheckParameters (sprint logic, forwardmove crop, view-angle
//			roll), Duck, LadderMove, UpdateStepSound. The kart never crouches,
//			climbs or plays footsteps, and its angles are its heading.
//-----------------------------------------------------------------------------
void CKartGameMovement::KartPlayerMove( void )
{
	VPROF( "CKartGameMovement::KartPlayerMove" );

	CHL2MP_Player *pKart = GetKartPlayer();

	// clear output applied velocity
	mv->m_outWishVel.Init();
	mv->m_outJumpVel.Init();

	DecayPunchAngle();

	MoveHelper()->ResetTouchList();				// Assume we don't touch anything

	ReduceTimers();

	// Which way the kart is going, for what counts as road (KartIsRoad).
	m_vecKartDir = KartForward( pKart->m_flKartYaw - pKart->m_flKartSlipAngle );
	m_flKartDirSpeed = pKart->m_flKartSpeed;

	// Always try and unstick us (we are alive and walking here, see ShouldKartMove).
	bool bStuck = false;
	if ( CheckInterval( STUCK ) )
	{
		bStuck = CheckStuck() != 0;
	}

	if ( !bStuck )
	{
		// Now that we are "unstuck", see where we are (water level, ground entity).
		// Unconditional: the optimized-movement shortcut in the base relies on
		// WalkMove's ground handling, which the kart does not run.
		CategorizePosition();

		// Store off the starting water level
		m_nOldWaterLevel = player->GetWaterLevel();

		// If we are not on ground, store off how fast we are moving down
		if ( player->GetGroundEntity() == NULL )
		{
			player->m_Local.m_flFallVelocity = -mv->m_vecVelocity[ 2 ];
		}

		m_nOnLadder = 0;

		// A kart does not crouch: keep the duck state cleared on both sides so the
		// hull, view offset and FL_DUCKING never diverge from the spawn state.
		player->m_Local.m_bDucked = false;
		player->m_Local.m_bDucking = false;
		player->m_Local.m_bInDuckJump = false;
		if ( player->GetFlags() & FL_DUCKING )
		{
			player->RemoveFlag( FL_DUCKING );
		}

		KartMove();
	}

	KartTouchBoostPads();

	// The entity faces its heading: the server's FinishMove writes these to the
	// entity angles, so the body yaw is the predicted kart yaw and nothing else.
	mv->m_vecAngles.Init( 0.0f, pKart->m_flKartYaw, 0.0f );
}

//-----------------------------------------------------------------------------
// Purpose: One tick of kart physics.
//
//			Inputs: forwardmove (throttle) and sidemove (steer), both analog (see
//			KartInputAxis), and IN_JUMP (hop and drift), from the usercmd. Never client-only convars:
//			the server has to reproduce this exactly.
//			State: m_flKartSpeed, m_flKartYaw, m_flKartSideSpeed, m_flKartReverseTime,
//			m_flKartBumpCooldown, the steering (m_flKartSteerRamp), the slip angle
//			(m_flKartSlipAngle) and the hop and drift state (m_nKartDriftDir,
//			m_flKartDriftBlend, m_flKartDriftTime, m_flKartHopTime), the
//			mini-turbo charge (m_flKartDriftCharge, m_nKartDriftTier), the boost
//			(m_flKartBoostEndTime, m_flKartBoostScale), the boost pads
//			(m_nKartPadsTouched, m_flKartPadNextBoost), the slipstream
//			(m_flKartDraftCharge, m_flKartDraftEndTime) and the hit reaction
//			(m_nKartHitState, m_flKartHitEndTime) on the player, all predicted.
//			Tuning: replicated convars, the same value on both sides.
//			Time: gpGlobals->frametime, which is TICK_INTERVAL on both sides, and
//			gpGlobals->curtime (the boost's and the hit's end), the predicted tick's time.
//
//			Steering: the input ramps m_flKartSteerRamp, which turns the heading.
//			The velocity follows the heading at the kart's grip, so it lags a few
//			degrees in a turn. A drift adds its own, fixed slip to that lag;
//			m_flKartSlipAngle is the sum. In the air the slip is whatever the real
//			velocity makes it, and the grip takes it up from there on landing.
//
//			Slopes: on the ground m_flKartSpeed is the speed along the road, so a
//			climb covers less ground; in the air it is the horizontal speed. The
//			road's slope along the direction of travel pulls on the kart and moves
//			its top speed (KartUpdateSpeed). A crest or the end of a ramp can throw
//			the kart (KartLeavesRoad), and landing turns the fall into speed along
//			the slope it lands on. On flat ground all of it comes to nothing.
//
//			Hits: only the server starts one (CHL2MP_Player::KartApplyHit); this
//			plays it out and ends it. A spin-out takes every input away and skids
//			to a stop at kart_spinout_decel (the spin itself is drawn only, see
//			GetKartHitSpinYaw). A stun keeps throttle and steering but no hop or
//			drift, under kart_stun_speed_scale of top speed. Neither lets a drift
//			give a mini-turbo or a boost run.
//
//			Kart bumps: only the server starts one (CHL2MP_Player::KartApplyBump).
//			Its push along the travel is in m_flKartSpeed, the push across it is
//			m_flKartSideSpeed: a slide on top of the drive that the tires stop at
//			kart_bump_kart_decay and a wall stops at once.
//
//			Off-road: see KartIsOffroad. Lower top speed and acceleration, and
//			slower turning for the lost grip.
//-----------------------------------------------------------------------------
void CKartGameMovement::KartMove( void )
{
	VPROF( "CKartGameMovement::KartMove" );

	CHL2MP_Player *pKart = GetKartPlayer();
	const float flFrametime = gpGlobals->frametime;
	bool bOnGround = ( player->GetGroundEntity() != NULL );	// a hop clears it below

	pKart->m_flKartBumpCooldown = MAX( 0.0f, pKart->m_flKartBumpCooldown - flFrametime );

	// A hit plays out until its end time, then control comes back.
	int nHit = pKart->m_nKartHitState;
	if ( nHit != KART_HIT_NONE && gpGlobals->curtime >= pKart->m_flKartHitEndTime )
	{
		nHit = KART_HIT_NONE;
		pKart->m_nKartHitState = nHit;
	}

	const bool bFrozen = ( player->GetFlags() & FL_FROZEN ) != 0;

	// Inputs. A frozen kart gets none and coasts to a stop, a spinning-out one
	// gets none and skids to a stop, a stunned one can't hop or drift.
	float flThrottle = 0.0f;
	float flSteer = 0.0f;
	bool bJumpHeld = false;
	bool bJumpPressed = false;
	if ( !bFrozen && nHit != KART_HIT_SPINOUT )
	{
		flThrottle = KartThrottleInput( mv->m_flForwardMove );
		flSteer = KartSteerInput( mv->m_flSideMove );
		if ( nHit == KART_HIT_NONE )
		{
			bJumpHeld = ( mv->m_nButtons & IN_JUMP ) != 0;
			bJumpPressed = bJumpHeld && !( mv->m_nOldButtons & IN_JUMP );
		}
	}

	if ( bFrozen || nHit != KART_HIT_NONE )
	{
		// Frozen mid-drift (round end, finish) or hit: the drift ends without a
		// mini-turbo, and any boost stops so the kart really coasts.
		pKart->m_flKartDriftCharge = 0.0f;
		pKart->m_nKartDriftTier = 0;
		pKart->m_flKartBoostEndTime = 0.0f;
	}

	KartUpdateDraft( !bFrozen && nHit == KART_HIT_NONE, flFrametime );

	pKart->m_nKartSteer = RoundFloatToInt( flSteer * KART_NET_STEER_MAX );	// only drawn: the wheels and steering wheel turn with it

	const bool bOffroad = KartIsOffroad( bOnGround );

	KartUpdateSteer( flSteer, flFrametime );
	const float flSteerRamp = pKart->m_flKartSteerRamp;

	// The tyres scrub speed off in a hard turn, but not in a drift. Coming out of
	// one the scrub eases in.
	float flScrub = 0.0f;
	if ( bOnGround && pKart->m_nKartDriftDir == 0 )
	{
		flScrub = kart_turn_scrub.GetFloat() * flSteerRamp * flSteerRamp * ( 1.0f - KartDriftWeight( pKart->m_flKartDriftBlend ) );
	}

	Vector vecStart = mv->GetAbsOrigin();

	// The road the kart is on, and how much of its direction of travel is down.
	// A frozen kart doesn't roll off a sloping grid.
	Vector vecRoadNormal( 0.0f, 0.0f, 1.0f );
	float flRoadHeight = vecStart.z;
	bool bRoad = false;
	float flDownhill = 0.0f;
	if ( bOnGround )
	{
		bRoad = KartRoadUnder( vecStart, vecRoadNormal, flRoadHeight );
		if ( !bRoad )
		{
			vecRoadNormal = KartGroundNormal();
		}
		if ( !bFrozen )
		{
			flDownhill = -KartAlongGround( m_vecKartDir, vecRoadNormal ).z;
		}
	}

	float flSpeed;
	if ( nHit == KART_HIT_SPINOUT )
	{
		// Skids to a stop from whatever speed the hit left, either way.
		pKart->m_flKartReverseTime = 0.0f;
		flSpeed = Approach( 0.0f, pKart->m_flKartSpeed, kart_spinout_decel.GetFloat() * flFrametime );
	}
	else
	{
		flSpeed = KartUpdateSpeed( pKart->m_flKartSpeed, flThrottle, flDownhill, bOffroad, flScrub, flFrametime );

		if ( nHit == KART_HIT_STUN )
		{
			flSpeed = MIN( flSpeed, kart_max_speed.GetFloat() * pKart->GetKartTopSpeedScale() * kart_stun_speed_scale.GetFloat() );
		}
	}

	// The part of the slip that is the velocity lagging the heading, not the drift.
	const float flOldSlip = pKart->m_flKartSlipAngle;
	float flLag = flOldSlip - KartDriftSlip( pKart->m_flKartDriftBlend );

	const bool bWasOnGround = bOnGround;
	KartUpdateHopAndDrift( flSpeed, flSteer, bJumpHeld, bJumpPressed, bOnGround, flFrametime );

	// Boost (a mini-turbo given just above, boost pads, items): the speed jumps
	// straight up to the boost's, whatever the throttle. When it ends,
	// KartUpdateSpeed brings the speed back down to top speed.
	if ( pKart->IsKartBoosting() )
	{
		flSpeed = MAX( flSpeed, kart_max_speed.GetFloat() * pKart->GetKartTopSpeedScale() * pKart->m_flKartBoostScale );
	}

	// Heading: positive yaw is left, so D (positive sidemove) decreases yaw.
	// Normal steering and the drift's turn rate are blended as a drift eases in or
	// out, so the kart never changes its turn rate in one tick.
	// Off-road there is less grip: both turn rates are lower.
	const float flGrip = bOffroad ? kart_offroad_grip_scale.GetFloat() : 1.0f;

	const float flDriftBlend = pKart->m_flKartDriftBlend;
	const float flDriftWeight = KartDriftWeight( flDriftBlend );

	// A hop steers like the ground, so it can swing the nose into a corner.
	const bool bFullSteer = bOnGround || pKart->m_flKartHopTime > 0.0f;
	const float flSteerYaw = -flSteerRamp * KartTurnRate( flSpeed, bFullSteer ) * ( 1.0f - flDriftWeight ) * flGrip * flFrametime;

	float flDriftYaw = 0.0f;
	if ( flDriftWeight > 0.0f )
	{
		// Drifting: the kart always turns the drift's way. Steering into the drift
		// tightens the turn, steering against it widens it, no steer is in between.
		const float flDir = ( flDriftBlend > 0.0f ) ? 1.0f : -1.0f;
		float flRate = RemapVal( flSteerRamp * flDir, -1.0f, 1.0f, kart_drift_turn_min.GetFloat(), kart_drift_turn_max.GetFloat() );
		if ( !bOnGround )
		{
			flRate *= kart_air_turn_scale.GetFloat();
		}
		flDriftYaw = -flDir * flRate * flDriftWeight * flGrip * flFrametime;
	}

	const float flYaw = AngleNormalize( pKart->m_flKartYaw + flSteerYaw + flDriftYaw );

	// The kart moves along its velocity yaw, which lags the heading by the slip
	// angle. On the ground normal steering turns only the heading and the grip
	// brings the velocity after it; in a drift the velocity turns along, held at
	// the drift's angle. In the air there is no grip, only air control toward
	// the heading. The body (render) yaw stays the heading.
	float flSlip = KartDriftSlip( flDriftBlend );
	if ( bOnGround )
	{
		flLag = clamp( flLag + flSteerYaw, -KART_MAX_LANDING_SLIP, KART_MAX_LANDING_SLIP );
		flSlip += flLag * ( 1.0f - MIN( KartGrip( flSpeed ) * flFrametime, 1.0f ) );

		// A drift takes over the slip the kart comes into it with (from the hop or
		// the turn before it): up to the drift's angle, the grip doesn't take it back.
		if ( pKart->m_nKartDriftDir != 0 )
		{
			const float flSide = -pKart->m_nKartDriftDir;	// the sign of the drift's slip
			const float flHeld = MIN( flOldSlip * flSide, kart_drift_slip_angle.GetFloat() );
			flSlip = MAX( flSlip * flSide, flHeld ) * flSide;
		}
	}
	pKart->m_flKartSlipAngle = flSlip;
	Vector vecMoveDir = KartForward( flYaw - flSlip );

	// The slide from another kart's bump, across the direction of travel.
	const Vector vecSideDir( vecMoveDir.y, -vecMoveDir.x, 0.0f );
	float flSide = Approach( 0.0f, pKart->m_flKartSideSpeed, kart_bump_kart_decay.GetFloat() * flFrametime );

	// Keep the base movement angles consistent with the heading for any helper
	// that reads them (the view angles are never used for movement in a kart).
	AngleVectors( QAngle( 0.0f, flYaw, 0.0f ), &m_vecForward, &m_vecRight, &m_vecUp );

	m_vecKartDir = vecMoveDir;
	m_flKartDirSpeed = flSpeed;

	// The velocity along the road the kart started the tick on, and how much of
	// it is horizontal (1 on flat ground).
	const Vector vecRoadDir = KartAlongGround( vecMoveDir, vecRoadNormal );
	const Vector vecRoadVelocity = vecRoadDir * flSpeed;
	const float flRun = vecRoadDir.Length2D();

	// The speed along the velocity yaw the move would keep with nothing in the way:
	// whatever the collisions take off it is what the bump check looks at.
	float flExpected;

	// The ground move followed the road without hitting anything.
	bool bClearMove = false;

	// What KartCollideBody took off the velocity along the velocity yaw on the ground.
	float flBodyTook = 0.0f;

	// Thrown off the road by this tick's move, and by the end of a ramp.
	bool bLeaves = false;
	bool bJump = false;

	// In the air: the velocity before the tick, before the move and after it.
	Vector vecAirStart = vec3_origin;
	Vector vecAirMove = vec3_origin;
	Vector vecAirEnd = vec3_origin;

	if ( bOnGround )
	{
		// On the ground the velocity is the velocity yaw times the speed, no
		// momentum sideways but a bump's: the kart goes where it points, less the slip.
		mv->m_vecVelocity = KartRoadVelocity( vecRoadNormal, flSpeed, flSide );
		flExpected = flSpeed;

		bClearMove = KartGroundMove( flSpeed, flSide );

		bLeaves = KartLeavesRoad( vecStart, vecRoadVelocity, bRoad, flRoadHeight, bJump );
		if ( bLeaves )
		{
			// A jump throws the kart up the ramp's way without costing it any
			// horizontal speed, so gaps can be built for the speed on the flat.
			SetGroundEntity( NULL );
			if ( bJump )
			{
				const float flDrive = DotProduct2D( mv->m_vecVelocity.AsVector2D(), vecMoveDir.AsVector2D() );
				mv->m_vecVelocity += vecMoveDir * ( flDrive / flRun - flDrive );
			}
			mv->m_vecVelocity.z = bJump ? vecRoadVelocity.z / flRun : vecRoadVelocity.z;
		}
		else
		{
			KartStayOnGround();
			mv->m_vecVelocity.z = 0.0f;
		}

		// The nose and tail, after the hull's move. What the walls take off the
		// velocity counts even when the hull's own move was clear.
		const Vector vecHullVelocity = mv->m_vecVelocity;
		if ( KartCollideBody( flYaw ) )
		{
			flBodyTook = DotProduct2D( ( vecHullVelocity - mv->m_vecVelocity ).AsVector2D(), vecMoveDir.AsVector2D() );
			if ( !bLeaves )
			{
				KartStayOnGround();
			}
		}
	}
	else
	{
		if ( bWasOnGround )
		{
			// Hopped: up from the road, whichever way that was going.
			mv->m_vecVelocity.z += vecRoadVelocity.z;
			flSpeed *= flRun;
		}
		vecAirStart = mv->m_vecVelocity;

		// Air control: the momentum turns toward the velocity yaw, a little each tick,
		// so the kart can line up a landing without steering like on the ground.
		float flBlend = clamp( kart_air_control.GetFloat() * flFrametime, 0.0f, 1.0f );
		mv->m_vecVelocity.x = Lerp( flBlend, mv->m_vecVelocity.x, vecMoveDir.x * flSpeed + vecSideDir.x * flSide );
		mv->m_vecVelocity.y = Lerp( flBlend, mv->m_vecVelocity.y, vecMoveDir.y * flSpeed + vecSideDir.y * flSide );
		flExpected = mv->m_vecVelocity.x * vecMoveDir.x + mv->m_vecVelocity.y * vecMoveDir.y;

		StartGravity();
		vecAirMove = mv->m_vecVelocity;
		TryPlayerMove();
		KartCollideBody( flYaw );
		vecAirEnd = mv->m_vecVelocity;
		FinishGravity();
	}

	// Set final flags.
	CategorizePosition();

	const bool bNowOnGround = ( player->GetGroundEntity() != NULL );

	// Driving off the ground keeps the climb (or drop) of the slope it left, so a
	// ramp gives some air instead of the kart dropping off its lip.
	if ( bOnGround && !bNowOnGround && !bLeaves )
	{
		mv->m_vecVelocity.z = vecRoadVelocity.z;
	}

	// Make sure velocity is valid.
	CheckVelocity();

	// If we are on ground, no downward velocity.
	if ( player->GetGroundEntity() != NULL )
	{
		mv->m_vecVelocity.z = 0.0f;
	}

	// What the collisions left of the velocity along the velocity yaw. On the ground
	// flExpected is along the road, so this is too; following the road onto another
	// slope turns the velocity but is no loss.
	float flAlong = mv->m_vecVelocity.x * vecMoveDir.x + mv->m_vecVelocity.y * vecMoveDir.y;
	if ( bClearMove )
	{
		flAlong = flExpected - flBodyTook / flRun;
	}
	else if ( bOnGround )
	{
		flAlong /= flRun;
	}

	// Landing: the velocity turns to run along the ground. That is no wall bump, so
	// both sides of the check below are taken after it, and the speed changes by
	// what the fall adds going downhill or takes off going uphill. Nothing on flat
	// ground, and landing on a slope that matches the flight keeps all the speed.
	float flLandingGain = 0.0f;
	if ( !bOnGround && bNowOnGround )
	{
		const Vector vecLandNormal = KartGroundNormal();
		const Vector vecExpected = vecAirMove - vecLandNormal * MIN( DotProduct( vecAirMove, vecLandNormal ), 0.0f );
		const Vector vecLeft = vecAirEnd - vecLandNormal * MIN( DotProduct( vecAirEnd, vecLandNormal ), 0.0f );
		flExpected = DotProduct2D( vecExpected.AsVector2D(), vecMoveDir.AsVector2D() );
		flAlong = DotProduct2D( vecLeft.AsVector2D(), vecMoveDir.AsVector2D() );
		flLandingGain = DotProduct( vecAirMove, KartAlongGround( vecMoveDir, vecLandNormal ) )
			- DotProduct2D( vecAirMove.AsVector2D(), vecMoveDir.AsVector2D() );

		// Only the fall into the slope is a rough landing, not the fall along it.
		const float flImpact = MAX( -DotProduct( vecAirStart, vecLandNormal ), 0.0f );
		player->m_Local.m_flFallVelocity = MIN( player->m_Local.m_flFallVelocity, flImpact );
	}

	CheckFalling();

	// Wall contact: the speed state follows what the collision left of the
	// velocity along the velocity yaw, so a glancing hit bleeds speed. A hit that
	// takes more than kart_bump_threshold off is a bump: the kart keeps only part
	// of what is left, thuds and drops out of any drift.
	// On the ground flExpected is flSpeed, so this is flAlong. In the air the
	// velocity trails it (air control); only the collision's share comes off the speed.
	flSpeed += flAlong - flExpected;

	if ( fabs( flExpected ) - fabs( flAlong ) > kart_bump_threshold.GetFloat() )
	{
		flSpeed *= kart_bump_restitution.GetFloat();

		// The drift's charge is lost: no mini-turbo off a wall.
		pKart->m_nKartDriftDir = 0;
		pKart->m_flKartDriftTime = 0.0f;
		pKart->m_flKartDriftCharge = 0.0f;
		pKart->m_nKartDriftTier = 0;

		if ( pKart->m_flKartBumpCooldown <= 0.0f )
		{
			pKart->m_flKartBumpCooldown = kart_bump_cooldown.GetFloat();

			// Predicted: the client plays it the first time it predicts the bump,
			// the server sends it to everyone else.
			CPASAttenuationFilter filter( player );
			filter.UsePredictionRules();
			player->EmitSound( filter, player->entindex(), "Kart.Impact" );
		}
	}

	// A wall in the way of the slide stops it. In the air the velocity trails the
	// slide (air control), so only the tires' share comes off there.
	if ( flSide != 0.0f && bOnGround )
	{
		float flSideLeft = mv->m_vecVelocity.x * vecSideDir.x + mv->m_vecVelocity.y * vecSideDir.y;
		flSide = clamp( flSideLeft, MIN( flSide, 0.0f ), MAX( flSide, 0.0f ) );
	}

	// Off the ground the slip is where the kart really goes, so it lands on that
	// line and the grip turns it from there instead of it snapping to the heading.
	if ( !bOnGround )
	{
		Vector2D vecTravel( mv->m_vecVelocity.x, mv->m_vecVelocity.y );
		vecTravel.x -= vecSideDir.x * flSide;	// a bump's slide isn't slip: it has its own state
		vecTravel.y -= vecSideDir.y * flSide;
		if ( flSpeed < 0.0f )
		{
			vecTravel *= -1.0f;		// reversing: the velocity points out of the back
		}
		if ( vecTravel.LengthSqr() > KART_MIN_SLIP_SPEED * KART_MIN_SLIP_SPEED )
		{
			pKart->m_flKartSlipAngle = AngleDiff( flYaw, RAD2DEG( atan2( vecTravel.y, vecTravel.x ) ) );
		}
	}

	pKart->m_flKartSideSpeed = flSide;

	if ( flLandingGain != 0.0f )
	{
		// Uphill can stop the kart but not turn it round.
		const float flLanded = clamp( flSpeed + flLandingGain, KART_NET_SPEED_MIN, KART_NET_SPEED_MAX );
		flSpeed = ( flSpeed * flLanded < 0.0f ) ? 0.0f : flLanded;
	}
	else if ( bOnGround && !bNowOnGround && !bJump )
	{
		flSpeed *= flRun;	// horizontal from here on
	}

	pKart->m_flKartSpeed = flSpeed;
	pKart->m_flKartYaw = flYaw;
	m_flKartDirSpeed = flSpeed;

	// Only drawn: the client tilts the kart model with it.
	pKart->m_vecKartGroundNormal = KartGroundNormal();
}

#ifndef CLIENT_DLL

// Most a follower's direction of travel may differ from the leader's, as a cosine
// (45 degrees), and the steepest line between the two (rise over run).
#define KART_DRAFT_MIN_ALIGN	0.707f
#define KART_DRAFT_MAX_SLOPE	0.5f

//-----------------------------------------------------------------------------
// Purpose: The nearest kart whose slipstream the current player is in: within
//			kart_draft_range_min to _max behind it and kart_draft_angle of
//			straight behind, both above kart_draft_min_speed and going roughly
//			the same way, with no wall between. "Behind" goes by the leader's
//			direction of travel, so a drifting kart's slipstream trails its path
//			and not its tail.
//-----------------------------------------------------------------------------
CHL2MP_Player *CKartGameMovement::KartFindDraftLeader( void )
{
	CHL2MP_Player *pKart = GetKartPlayer();

	const float flRangeMax = kart_draft_range_max.GetFloat();
	const float flAngle = kart_draft_angle.GetFloat();
	if ( kart_draft_bonus.GetFloat() <= 0.0f || flRangeMax <= 0.0f || flAngle <= 0.0f )
		return NULL;

	const float flMinSpeed = kart_max_speed.GetFloat() * kart_draft_min_speed.GetFloat();
	if ( pKart->GetKartSpeed() <= flMinSpeed )
		return NULL;

	const float flMinCos = cos( DEG2RAD( MIN( flAngle, 90.0f ) ) );
	const Vector vecOrigin = mv->GetAbsOrigin();
	const Vector vecDir = KartForward( pKart->GetKartYaw() - pKart->GetKartSlipAngle() );

	CHL2MP_Player *pBest = NULL;
	float flBestDist = flRangeMax;

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CHL2MP_Player *pLeader = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		if ( !pLeader || pLeader == pKart || !pLeader->IsInKart() || !pLeader->IsAlive() || pLeader->IsObserver() )
			continue;

		if ( pLeader->GetKartSpeed() <= flMinSpeed )
			continue;

		Vector vecToLeader = pLeader->GetAbsOrigin() - vecOrigin;
		const float flRise = fabs( vecToLeader.z );
		vecToLeader.z = 0.0f;
		const float flDist = VectorNormalize( vecToLeader );
		if ( flDist < kart_draft_range_min.GetFloat() || flDist > flBestDist || flRise > flDist * KART_DRAFT_MAX_SLOPE )
			continue;

		const Vector vecLeaderDir = KartForward( pLeader->GetKartYaw() - pLeader->GetKartSlipAngle() );
		if ( DotProduct( vecToLeader, vecLeaderDir ) < flMinCos || DotProduct( vecDir, vecLeaderDir ) < KART_DRAFT_MIN_ALIGN )
			continue;

		trace_t tr;
		UTIL_TraceLine( vecOrigin + KART_VIEW, pLeader->GetAbsOrigin() + KART_VIEW, MASK_SOLID_BRUSHONLY, pKart, COLLISION_GROUP_NONE, &tr );
		if ( tr.fraction < 1.0f )
			continue;

		pBest = pLeader;
		flBestDist = flDist;
	}

	return pBest;
}

#endif // !CLIENT_DLL

//-----------------------------------------------------------------------------
// Purpose: Slipstream for one tick, before the speed.
//
//			Whether the kart is in one (m_bKartInDraft) depends on the other
//			karts, which the client only has interpolated, in the past. So the
//			server decides it and networks it, and prediction runs on the last
//			value received. Everything that follows from it is predicted here:
//			kart_draft_charge_time in the slipstream starts the bonus
//			(m_flKartDraftEndTime), which staying in it keeps up and which runs
//			out kart_draft_linger after leaving. Leaving loses the charge, but
//			coming back while the bonus still runs renews it.
//-----------------------------------------------------------------------------
void CKartGameMovement::KartUpdateDraft( bool bAllowed, float flFrametime )
{
	CHL2MP_Player *pKart = GetKartPlayer();

#ifndef CLIENT_DLL
	CHL2MP_Player *pLeader = bAllowed ? KartFindDraftLeader() : NULL;
	pKart->m_bKartInDraft = ( pLeader != NULL );
#endif

	if ( !bAllowed || kart_draft_bonus.GetFloat() <= 0.0f )
	{
		pKart->m_flKartDraftCharge = 0.0f;
		pKart->m_flKartDraftEndTime = 0.0f;
		return;
	}

	if ( !pKart->m_bKartInDraft )
	{
		pKart->m_flKartDraftCharge = 0.0f;
		return;
	}

	// The charge stops at full, so it isn't networked every tick of a long tow.
	const float flChargeTime = MAX( kart_draft_charge_time.GetFloat(), 0.0f );
	const bool bHadBonus = pKart->HasKartDraftBonus();
	pKart->m_flKartDraftCharge = bHadBonus ? flChargeTime : MIN( pKart->m_flKartDraftCharge + flFrametime, flChargeTime );

	if ( pKart->m_flKartDraftCharge >= flChargeTime )
	{
		// At least this tick, so a linger of 0 still gives the bonus in the slipstream.
		pKart->m_flKartDraftEndTime = gpGlobals->curtime + MAX( kart_draft_linger.GetFloat(), 2.0f * flFrametime );

#ifndef CLIENT_DLL
		if ( !bHadBonus && kart_debug_server.GetBool() )
		{
			Msg( "[kart] %s: slipstream bonus behind %s\n", pKart->GetPlayerName(), pLeader->GetPlayerName() );
		}
#endif
	}
}

//-----------------------------------------------------------------------------
// Purpose: Whether the kart is on off-road ground and not boosting. Worked out
//			from the predicted origin every tick, so there is no state to network.
//			A hop counts as being on the ground below it, or hopping across grass
//			would dodge the penalty; a kart in the air off a ramp is not off-road.
//-----------------------------------------------------------------------------
bool CKartGameMovement::KartIsOffroad( bool bOnGround )
{
	CHL2MP_Player *pKart = GetKartPlayer();
	if ( pKart->IsKartBoosting() )
		return false;

	if ( !bOnGround && pKart->m_flKartHopTime <= 0.0f )
		return false;

	return KartIsOffroadSurface( KartGroundSurface( mv->GetAbsOrigin(), player ) );
}

//-----------------------------------------------------------------------------
// Purpose: Hop and drift state for one tick, before the heading and the move.
//
//			Hop: jump pressed (not held over from an earlier tick) on the ground
//			throws the kart up at kart_hop_velocity; m_flKartHopTime counts its
//			airtime and clears on landing. There is no hop in the air.
//
//			Drift: on the ground (including the tick a hop lands) with jump held,
//			at least kart_drift_min_steer of steering and kart_drift_min_speed forward, the kart
//			drifts the way it is steering, and keeps that direction until jump is
//			released, the speed drops below the minimum or it bumps a wall (see
//			KartMove). The direction is the steer sign: +1 right, -1 left.
//
//			Mini-turbo: a drift charges m_flKartDriftCharge, faster steering into
//			it (kart_turbo_charge_max) than against it (kart_turbo_charge_min), and
//			m_nKartDriftTier is the kart_turbo_tierN_time it has passed. Releasing
//			jump ends the drift with a boost of that tier's duration. A drift that
//			ends below the minimum speed (here) or on a bump (KartMove) gives none.
//
//			Blend: m_flKartDriftBlend moves to the drift's side while it lasts and
//			back to zero once it ends. KartMove eases the turn rate and the slip
//			angle with it, over KartDriftBlendTime seconds.
//-----------------------------------------------------------------------------
void CKartGameMovement::KartUpdateHopAndDrift( float flSpeed, float flSteer, bool bJumpHeld, bool bJumpPressed, bool &bOnGround, float flFrametime )
{
	CHL2MP_Player *pKart = GetKartPlayer();

	if ( bOnGround )
	{
		pKart->m_flKartHopTime = 0.0f;

		if ( bJumpPressed )
		{
			mv->m_vecVelocity.z = kart_hop_velocity.GetFloat();
			SetGroundEntity( NULL );
			bOnGround = false;
		}
	}

	if ( !bOnGround && ( bJumpPressed || pKart->m_flKartHopTime > 0.0f ) )
	{
		pKart->m_flKartHopTime += flFrametime;
	}

	int nDir = pKart->m_nKartDriftDir;
	const float flMinSpeed = kart_drift_min_speed.GetFloat();

	if ( nDir != 0 && ( !bJumpHeld || flSpeed < flMinSpeed ) )
	{
		if ( !bJumpHeld )
		{
			KartReleaseTurbo( pKart->m_nKartDriftTier );
		}
		nDir = 0;
	}
	else if ( nDir == 0 && bOnGround && bJumpHeld && flSteer != 0.0f && fabs( flSteer ) >= kart_drift_min_steer.GetFloat() && flSpeed >= flMinSpeed )
	{
		nDir = ( flSteer > 0.0f ) ? 1 : -1;
	}

	pKart->m_nKartDriftDir = nDir;
	pKart->m_flKartDriftTime = ( nDir != 0 ) ? pKart->m_flKartDriftTime + flFrametime : 0.0f;

	if ( nDir != 0 )
	{
		float flChargeRate = RemapVal( flSteer * nDir, -1.0f, 1.0f, kart_turbo_charge_min.GetFloat(), kart_turbo_charge_max.GetFloat() );
		pKart->m_flKartDriftCharge += flChargeRate * flFrametime;
	}
	else
	{
		pKart->m_flKartDriftCharge = 0.0f;
	}
	pKart->m_nKartDriftTier = KartTurboTier( pKart->m_flKartDriftCharge );

	pKart->m_flKartDriftBlend = Approach( nDir, pKart->m_flKartDriftBlend, flFrametime / MAX( KartDriftBlendTime(), 0.001f ) );
}

//-----------------------------------------------------------------------------
// Purpose: Mini-turbo tier (0 for none, up to 3) a drift charge has reached.
//-----------------------------------------------------------------------------
int CKartGameMovement::KartTurboTier( float flCharge )
{
	if ( flCharge >= kart_turbo_tier3_time.GetFloat() )
		return 3;
	if ( flCharge >= kart_turbo_tier2_time.GetFloat() )
		return 2;
	if ( flCharge >= kart_turbo_tier1_time.GetFloat() )
		return 1;
	return 0;
}

//-----------------------------------------------------------------------------
// Purpose: The boost for releasing a drift at nTier (none for tier 0).
//-----------------------------------------------------------------------------
void CKartGameMovement::KartReleaseTurbo( int nTier )
{
	float flDuration;
	switch ( nTier )
	{
	case 1:		flDuration = kart_turbo_tier1_duration.GetFloat(); break;
	case 2:		flDuration = kart_turbo_tier2_duration.GetFloat(); break;
	case 3:		flDuration = kart_turbo_tier3_duration.GetFloat(); break;
	default:	return;
	}

	GetKartPlayer()->KartGiveBoost( flDuration, kart_boost_scale.GetFloat() );
}

//-----------------------------------------------------------------------------
// Purpose: Boost pads, tested where the command left the kart, after the move:
//			the boost starts with the next command's speed. Only entering a pad
//			counts, so m_nKartPadsTouched remembers which ones the kart was in. An
//			entry that gives nothing (hit, or the pad's cooldown for this kart is
//			running) is used up: the kart has to leave and come back.
//-----------------------------------------------------------------------------
void CKartGameMovement::KartTouchBoostPads( void )
{
	CHL2MP_Player *pKart = GetKartPlayer();
	const unsigned int nWasTouching = (unsigned int)pKart->m_nKartPadsTouched;
	unsigned int nTouching = 0;

	for ( int i = 0; i < KART_MAX_BOOST_PADS; i++ )
	{
		CKartBoostPad *pPad = CKartBoostPad::GetPad( i );
		if ( !pPad || !pPad->IsTouchingHull( mv->GetAbsOrigin(), GetPlayerMins(), GetPlayerMaxs() ) )
			continue;

		nTouching |= ( 1u << i );
		if ( nWasTouching & ( 1u << i ) )
			continue;

		// A hit stops any boost (see KartMove), so a kart that is hit gets nothing.
		if ( pKart->IsKartHit() || gpGlobals->curtime < pKart->m_flKartPadNextBoost[i] )
			continue;

#ifdef CLIENT_DLL
		if ( !pPad->IsPredicted() )
			continue;
#else
		if ( !pPad->PassesTriggerFilters( pKart ) )
			continue;
#endif

		pKart->m_flKartPadNextBoost.Set( i, gpGlobals->curtime + pPad->GetCooldown() );
		pKart->KartGiveBoost( pPad->GetBoostDuration(), pPad->GetBoostScale() );
		pPad->OnKartBoosted( pKart );
	}

	pKart->m_nKartPadsTouched = (int)nTouching;
}

//-----------------------------------------------------------------------------
// Purpose: The kart's speed after one tick of throttle (1 full, -1 full brake or
//			reverse, 0 none). Signed: negative is reversing. Also runs the reverse
//			delay timer.
//			Part throttle holds that part of top speed and gets there that much
//			slower; above it the kart coasts down. Part brake brakes that much
//			softer, and reverses that much slower.
//			Above top speed (a boost just ended) it slows back down to it at
//			kart_boost_decay whatever the throttle, or harder when braking.
//			Top speed is kart_max_speed times the kart's top speed scale (kart
//			bots' difficulty and rubber-banding), plus the slipstream bonus, times kart_offroad_speed_scale
//			off-road: driving onto grass slows the kart like a boost ending does.
//			Braking and reversing are the same everywhere. A hard turn takes flScrub
//			of the top speed off: above what is left the kart slows down to it,
//			throttle or not.
//
//			flDownhill is the sine of the road's slope along the kart's nose,
//			positive with the nose down. Gravity along it (kart_slope_gravity)
//			adds to or works against every rate here, and top speed changes by
//			kart_slope_top_speed times it. A kart too fast for the hill it is on,
//			but not above its flat top speed, just rolls down to the hill's.
//			With no throttle it rolls away once gravity beats kart_coast_decel.
//-----------------------------------------------------------------------------
float CKartGameMovement::KartUpdateSpeed( float flSpeed, float flThrottle, float flDownhill, bool bOffroad, float flScrub, float flFrametime )
{
	CHL2MP_Player *pKart = GetKartPlayer();

	const float flGravity = flDownhill * kart_slope_gravity.GetFloat() * GetCurrentGravity();
	const float flCoastDecel = kart_coast_decel.GetFloat();
	float flFlatMaxSpeed = kart_max_speed.GetFloat() * pKart->GetKartTopSpeedScale() * ( bOffroad ? kart_offroad_speed_scale.GetFloat() : 1.0f );
	if ( pKart->HasKartDraftBonus() )
	{
		flFlatMaxSpeed *= 1.0f + kart_draft_bonus.GetFloat();
	}
	const float flAccelScale = bOffroad ? kart_offroad_accel_scale.GetFloat() : 1.0f;
	const float flMaxSpeed = flFlatMaxSpeed * MAX( 1.0f + flDownhill * kart_slope_top_speed.GetFloat(), 0.1f );
	if ( flSpeed > flMaxSpeed )
	{
		pKart->m_flKartReverseTime = 0.0f;

		float flRate = flCoastDecel;
		if ( flSpeed > flFlatMaxSpeed )
		{
			flRate = kart_boost_decay.GetFloat();
		}
		else if ( flThrottle > 0.0f && flGravity < 0.0f )
		{
			flRate = 0.0f;	// a run-up: the engine takes the friction, gravity slows it
		}
		if ( flThrottle < 0.0f )
		{
			flRate = MAX( flRate, kart_brake_decel.GetFloat() * -flThrottle );
		}

		return Approach( flMaxSpeed, flSpeed, KartSlowRate( flRate, flGravity ) * flFrametime );
	}

	const float flTurnSpeed = flMaxSpeed * ( 1.0f - flScrub );
	if ( flSpeed > flTurnSpeed && flThrottle >= 0.0f )
	{
		pKart->m_flKartReverseTime = 0.0f;
		return Approach( flTurnSpeed, flSpeed, KartSlowRate( kart_accel.GetFloat(), flGravity ) * flFrametime );
	}

	if ( flThrottle > 0.0f )
	{
		pKart->m_flKartReverseTime = 0.0f;

		const float flTarget = MIN( flMaxSpeed * flThrottle, flTurnSpeed );
		if ( flSpeed > flTarget )
			return Approach( flTarget, flSpeed, KartSlowRate( flCoastDecel, flGravity ) * flFrametime );

		// Still rolling backwards: brake. Otherwise a punchy launch, then a slower
		// climb to top speed (and a slow-down to it if above).
		float flRate;
		if ( flSpeed < 0.0f )
			flRate = kart_brake_decel.GetFloat();
		else if ( flSpeed < kart_accel_low_threshold.GetFloat() )
			flRate = kart_accel_low.GetFloat() * flAccelScale;
		else
			flRate = kart_accel.GetFloat() * flAccelScale;

		// Gravity helps or hinders the engine. Less than full throttle on a hill
		// too steep for it slips back no faster than with no throttle at all.
		flRate = MAX( flRate * flThrottle + flGravity, MIN( flGravity + flCoastDecel, 0.0f ) );
		if ( flRate < 0.0f )
			return flSpeed + flRate * flFrametime;	// too steep for the engine

		return Approach( flTarget, flSpeed, flRate * flFrametime );
	}

	if ( flThrottle < 0.0f )
	{
		const float flBrakeStep = kart_brake_decel.GetFloat() * -flThrottle * flFrametime;
		const float flReverseSpeed = kart_reverse_speed.GetFloat() * -flThrottle;

		if ( flSpeed > KART_STOPPED_SPEED )
		{
			// Rolling forward: brake.
			pKart->m_flKartReverseTime = 0.0f;
			return Approach( 0.0f, flSpeed, KartSlowRate( kart_brake_decel.GetFloat() * -flThrottle, flGravity ) * flFrametime );
		}

		if ( flSpeed >= -KART_STOPPED_SPEED && pKart->m_flKartReverseTime < kart_reverse_delay.GetFloat() )
		{
			// Stopped: hold still for kart_reverse_delay before backing up, so
			// braking to a stop does not roll straight into reverse.
			pKart->m_flKartReverseTime += flFrametime;
			return Approach( 0.0f, flSpeed, flBrakeStep );
		}

		return Approach( -flReverseSpeed, flSpeed, KartSlowRate( kart_reverse_accel.GetFloat() * -flThrottle, flGravity ) * flFrametime );
	}

	pKart->m_flKartReverseTime = 0.0f;

	// Rolling: gravity pulls, friction holds against whichever way that goes.
	// Backwards it gets no faster than reversing.
	const float flRolled = Approach( 0.0f, flSpeed + flGravity * flFrametime, flCoastDecel * flFrametime );
	return MAX( flRolled, MIN( flSpeed, -kart_reverse_speed.GetFloat() ) );
}

//-----------------------------------------------------------------------------
// Purpose: A deceleration with gravity pulling the kart forward at flGravity
//			(negative uphill, which helps). It keeps at least the coasting rate,
//			so the brakes hold on any hill.
//-----------------------------------------------------------------------------
float CKartGameMovement::KartSlowRate( float flRate, float flGravity )
{
	return MAX( flRate - flGravity, MIN( flRate, kart_coast_decel.GetFloat() ) );
}

//-----------------------------------------------------------------------------
// Purpose: Moves the applied steering toward the input: full in kart_steer_ramp
//			seconds, back to straight in kart_steer_return, and at both rates
//			together while it is still turned the other way (counter-steer).
//-----------------------------------------------------------------------------
void CKartGameMovement::KartUpdateSteer( float flInput, float flFrametime )
{
	CHL2MP_Player *pKart = GetKartPlayer();
	const float flSteer = pKart->m_flKartSteerRamp;

	// The floor is under a tick, so 0 seconds is at once.
	const float flRampStep = flFrametime / MAX( kart_steer_ramp.GetFloat(), 0.001f );
	const float flReturnStep = flFrametime / MAX( kart_steer_return.GetFloat(), 0.001f );

	float flStep;
	if ( flInput * flSteer < 0.0f )
		flStep = flRampStep + flReturnStep;
	else if ( fabs( flInput ) < fabs( flSteer ) )
		flStep = flReturnStep;
	else
		flStep = flRampStep;

	pKart->m_flKartSteerRamp = Approach( flInput, flSteer, flStep );
}

//-----------------------------------------------------------------------------
// Purpose: Grip for a speed: kart_grip at a standstill to kart_grip_high_speed at
//			top speed.
//-----------------------------------------------------------------------------
float CKartGameMovement::KartGrip( float flSpeed )
{
	const float flMaxSpeed = MAX( kart_max_speed.GetFloat(), 1.0f );
	return RemapValClamped( fabs( flSpeed ) / flMaxSpeed, 0.0f, 1.0f, kart_grip.GetFloat(), kart_grip_high_speed.GetFloat() );
}

//-----------------------------------------------------------------------------
// Purpose: Signed steering rate in degrees per second for a speed: tight at low
//			speed, wide at top speed, none when (nearly) stopped, reduced in the
//			air, and mirrored in reverse like a car.
//-----------------------------------------------------------------------------
float CKartGameMovement::KartTurnRate( float flSpeed, bool bOnGround )
{
	float flAbsSpeed = fabs( flSpeed );
	if ( flAbsSpeed < kart_turn_min_speed.GetFloat() )
		return 0.0f;

	float flMaxSpeed = MAX( kart_max_speed.GetFloat(), 1.0f );
	float flRate = RemapValClamped( flAbsSpeed / flMaxSpeed, 0.0f, 1.0f, kart_turn_rate_low.GetFloat(), kart_turn_rate_high.GetFloat() );

	if ( !bOnGround )
	{
		flRate *= kart_air_turn_scale.GetFloat();
	}

	return ( flSpeed < 0.0f ) ? -flRate : flRate;
}

//-----------------------------------------------------------------------------
// Purpose: Moves the kart along the ground for one tick at mv->m_vecVelocity
//			(KartRoadVelocity of flSpeed and flSide). Where the road changes slope the kart turns
//			to follow it and keeps its speed. Anything that isn't road (walls,
//			kerbs, props) gets the ordinary step or slide, from the start. True
//			when there was nothing of that kind in the way.
//-----------------------------------------------------------------------------
bool CKartGameMovement::KartGroundMove( float flSpeed, float flSide )
{
	const Vector vecStart = mv->GetAbsOrigin();
	const Vector vecVelocity = mv->m_vecVelocity;
	Vector vecFirstDest = vecStart + vecVelocity * gpGlobals->frametime;
	Vector vecDest = vecFirstDest;
	float flTimeLeft = gpGlobals->frametime;
	trace_t pmFirst;

	for ( int i = 0; i < 4; i++ )
	{
		trace_t pm;
		TracePlayerBBox( mv->GetAbsOrigin(), vecDest, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, pm );
		if ( i == 0 )
		{
			pmFirst = pm;
		}

		if ( pm.fraction == 1.0f )
		{
			if ( i > 0 )
			{
				// A box swept along terrain can end up inside it (see TryPlayerMove).
				trace_t stuck;
				TracePlayerBBox( pm.endpos, pm.endpos, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, stuck );
				if ( stuck.startsolid || stuck.fraction != 1.0f )
					break;
			}
			mv->SetAbsOrigin( pm.endpos );
			return true;
		}

		if ( pm.startsolid || pm.allsolid || !KartIsRoad( pm.plane.normal ) )
			break;

		MoveHelper()->AddToTouched( pm, mv->m_vecVelocity );

		mv->SetAbsOrigin( pm.endpos );
		mv->m_vecVelocity = KartRoadVelocity( pm.plane.normal, flSpeed, flSide );
		flTimeLeft -= flTimeLeft * pm.fraction;
		vecDest = pm.endpos + mv->m_vecVelocity * flTimeLeft + pm.plane.normal * DIST_EPSILON;
	}

	mv->SetAbsOrigin( vecStart );
	mv->m_vecVelocity = vecVelocity;
	if ( KartBankStep( vecFirstDest ) )
		return true;

	StepMove( vecFirstDest, pmFirst );
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Steps over a joint between two pieces of a bank, which StepMove() can't:
//			it only steps onto ground a player can stand on. False, with the kart
//			where it was, when this isn't one.
//-----------------------------------------------------------------------------
bool CKartGameMovement::KartBankStep( const Vector &vecDest )
{
	const Vector vecStart = mv->GetAbsOrigin();
	const Vector vecStep( 0.0f, 0.0f, player->m_Local.m_flStepSize );
	trace_t pm;

	TracePlayerBBox( vecStart, vecStart + vecStep, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, pm );
	if ( pm.startsolid )
		return false;

	const Vector vecUp = pm.endpos;
	const Vector vecOver( vecDest.x, vecDest.y, vecUp.z );
	TracePlayerBBox( vecUp, vecOver, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, pm );
	if ( pm.startsolid || pm.fraction != 1.0f )
		return false;

	TracePlayerBBox( vecOver, vecOver - vecStep * 2.0f, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, pm );
	if ( pm.startsolid || pm.fraction == 1.0f || pm.plane.normal.z >= KART_ROAD_NORMAL_Z )
		return false;

	// No steeper up than a bank may be driven: a wall is no joint.
	Vector vecNormal = pm.plane.normal;
	const float flMoved = ( vecOver - vecStart ).Length2D();
	if ( pm.endpos.z - vecStart.z > flMoved + 1.0f || !KartOnRoad( pm.endpos, vecNormal ) )
		return false;

	mv->SetAbsOrigin( pm.endpos );
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Whether the kart takes off at the end of a ground move, which started
//			at vecStart with vecRoadVelocity along the road (at flRoadHeight under
//			its middle, if bRoad). It does when
//			- it was climbing and the road ends in a drop, at any speed (bJump);
//			- the road bends down (a crest) and it goes faster than kart_crest_speed.
//-----------------------------------------------------------------------------
bool CKartGameMovement::KartLeavesRoad( const Vector &vecStart, const Vector &vecRoadVelocity, bool bRoad, float flRoadHeight, bool &bJump ) const
{
	const Vector &vecOrigin = mv->GetAbsOrigin();
	Vector vecNormal;
	float flHeight;
	const bool bRoadNow = KartRoadUnder( vecOrigin, vecNormal, flHeight );

	if ( bRoad && vecRoadVelocity.z > KART_LIP_MIN_CLIMB )
	{
		// A road going down is no steeper than about 45 degrees: more is a drop.
		const float flMoved = ( vecOrigin - vecStart ).Length2D();
		if ( !bRoadNow || flRoadHeight - flHeight > flMoved + 2.0f )
		{
			bJump = true;
			return true;
		}
	}

	return bRoadNow && fabs( m_flKartDirSpeed ) > kart_crest_speed.GetFloat()
		&& DotProduct( vecRoadVelocity, vecNormal ) > KART_CREST_MIN_LAUNCH;
}

//-----------------------------------------------------------------------------
// Purpose: CGameMovement::StayOnGround() for the kart: puts it back down on the
//			road after a move, up to a step's height below, on banks too.
//-----------------------------------------------------------------------------
void CKartGameMovement::KartStayOnGround( void )
{
	trace_t trace;
	Vector start( mv->GetAbsOrigin() );
	Vector end( mv->GetAbsOrigin() );
	start.z += 2.0f;
	end.z -= player->m_Local.m_flStepSize;

	TracePlayerBBox( mv->GetAbsOrigin(), start, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, trace );
	start = trace.endpos;

	TracePlayerBBox( start, end, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, trace );
	Vector vecNormal = trace.plane.normal;
	if ( trace.fraction > 0.0f && trace.fraction < 1.0f && !trace.startsolid && KartOnRoad( trace.endpos, vecNormal ) )
	{
		// Not for less than an origin can be networked at (see StayOnGround).
		if ( fabs( mv->GetAbsOrigin().z - trace.endpos.z ) > 0.5f * COORD_RESOLUTION )
		{
			mv->SetAbsOrigin( trace.endpos );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Whether the kart is on the ground. The base goes by the upward speed
//			and a fixed steepness; a kart going up a hill moves up fast, and drives
//			on banks. So here the ground is anything KartIsRoad says, and a kart in
//			the air stays there while it moves away from the road.
//-----------------------------------------------------------------------------
void CKartGameMovement::CategorizePosition( void )
{
	const bool bWasOnGround = ( player->GetGroundEntity() != NULL );
	const Vector vecVelocity = mv->m_vecVelocity;

	BaseClass::CategorizePosition();	// water, surface and ordinary ground

	if ( !ShouldKartMove() )
		return;

	trace_t pm;
	const Vector &vecOrigin = mv->GetAbsOrigin();
	TracePlayerBBox( vecOrigin, vecOrigin - Vector( 0.0f, 0.0f, 2.0f ), PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, pm );
	Vector vecNormal = pm.plane.normal;
	if ( !pm.m_pEnt || !KartOnRoad( vecOrigin, vecNormal ) )
		return;

	if ( !bWasOnGround )
	{
		// Just past a crest the hull's back edge is still over the top while the
		// middle is over the way down: the road that falls away faster counts.
		float flSeparation = DotProduct( vecVelocity, vecNormal );
		Vector vecRoadNormal;
		float flRoadHeight;
		if ( KartRoadUnder( vecOrigin, vecRoadNormal, flRoadHeight )
			&& DotProduct2D( vecRoadNormal.AsVector2D(), vecVelocity.AsVector2D() ) > DotProduct2D( vecNormal.AsVector2D(), vecVelocity.AsVector2D() ) )
		{
			flSeparation = MAX( flSeparation, DotProduct( vecVelocity, vecRoadNormal ) );
		}

		if ( flSeparation > KART_SEPARATION_SPEED )
		{
			SetGroundEntity( NULL );
			mv->m_vecVelocity = vecVelocity;
			return;
		}
	}

	if ( player->GetGroundEntity() == NULL )
	{
		SetGroundEntity( &pm );
	}
}

//-----------------------------------------------------------------------------
// Purpose: The normal of the ground under the kart, from the same short hull
//			trace down CategorizePosition grounds it with. Straight up in the air
//			and on anything too steep to stand on.
//-----------------------------------------------------------------------------
Vector CKartGameMovement::KartGroundNormal( void )
{
	if ( player->GetGroundEntity() == NULL )
		return Vector( 0.0f, 0.0f, 1.0f );

	trace_t pm;
	const Vector &vecOrigin = mv->GetAbsOrigin();
	TracePlayerBBox( vecOrigin, vecOrigin - Vector( 0.0f, 0.0f, 4.0f ), PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, pm );

	Vector vecNormal = pm.plane.normal;
	if ( pm.fraction == 1.0f || pm.startsolid || !KartOnRoad( vecOrigin, vecNormal ) )
		return Vector( 0.0f, 0.0f, 1.0f );

	return vecNormal;
}

//-----------------------------------------------------------------------------
// Purpose: The hull is a box that doesn't turn, 28 units short of the nose and 31 of
//			the tail. After its move this pushes the kart's body, which does turn, out
//			of walls, and takes away the velocity into them. KartMove then bleeds the speed
//			or makes it a bump, like for a hull collision. Other karts are left to
//			kart_contact.cpp.
//
//			Everything comes from the predicted origin, velocity and heading, so
//			there is no state to network.
//
//			Where the kart doesn't fit (sideways in a gap shorter than it is) the
//			walls are left to the hull alone: it clips, but isn't shaken about.
//-----------------------------------------------------------------------------
bool CKartGameMovement::KartCollideBody( float flYaw )
{
	VPROF( "CKartGameMovement::KartCollideBody" );

	const Vector vecForward = KartForward( flYaw );
	const Vector vecStart = mv->GetAbsOrigin();

	KartPushOut( vecForward );

	return mv->GetAbsOrigin() != vecStart;
}

//-----------------------------------------------------------------------------
// Purpose: Finds the shortest move that satisfies every contact, makes it with the
//			hull, and looks again from there: the move can run into something else.
//-----------------------------------------------------------------------------
bool CKartGameMovement::KartPushOut( const Vector &vecForward )
{
	const Vector vecStart = mv->GetAbsOrigin();

	// Depths in here are from vecStart, whatever pass found the contact.
	KartContact_t contacts[KART_MAX_CONTACTS];
	int nContacts = 0;

	Vector vecMoved = vec3_origin;
	int nSolved = 0;	// contacts the last push was made for
	for ( int nPass = 0; nPass < KART_PUSH_PASSES; nPass++ )
	{
		const int nOld = nContacts;
		nContacts = KartProbeWalls( vecForward, contacts, nContacts );
		for ( int i = nOld; i < nContacts; i++ )
		{
			contacts[i].flDepth += DotProduct( vecMoved, contacts[i].vecNormal );
		}

		if ( nContacts == nSolved )
			break;
		nSolved = nContacts;

		Vector vecPush = vec3_origin;
		for ( int nStep = 0; nStep < 16; nStep++ )
		{
			for ( int i = 0; i < nContacts; i++ )
			{
				const float flLeft = contacts[i].flDepth - DotProduct( vecPush, contacts[i].vecNormal );
				if ( flLeft > 0.0f )
				{
					vecPush += contacts[i].vecNormal * flLeft;
				}
			}
		}

		trace_t tr;
		KartPushHull( vecStart, vecPush, tr );
		vecMoved = mv->GetAbsOrigin() - vecStart;
		vecMoved.z = 0.0f;

		// The hull ran into something: the next pass has to go round it.
		if ( tr.fraction < 1.0f && nContacts < KART_MAX_CONTACTS )
		{
			Vector vecNormal( tr.plane.normal.x, tr.plane.normal.y, 0.0f );
			if ( VectorNormalize( vecNormal ) > 0.1f )
			{
				KartContact_t &contact = contacts[nContacts++];
				contact.vecNormal = vecNormal;
				contact.flDepth = DotProduct( vecMoved, vecNormal );
			}
		}
	}

	for ( int i = 0; i < nContacts; i++ )
	{
		if ( contacts[i].flDepth - DotProduct( vecMoved, contacts[i].vecNormal ) > KART_CONTACT_MAX_LEFT )
		{
			mv->SetAbsOrigin( vecStart );
			return false;
		}
	}

	const float flMaxPush = KART_MAX_PUSH + fabs( GetKartPlayer()->GetKartSpeed() ) * gpGlobals->frametime;
	const float flPushed = vecMoved.Length2D();
	if ( flPushed > flMaxPush )
	{
		trace_t tr;
		KartPushHull( vecStart, vecMoved * ( flMaxPush / flPushed ), tr );
	}

	// Slide along the walls. In a corner there is nowhere to slide to.
	Vector vecVelocity = mv->m_vecVelocity;
	bool bBlocked = false;
	for ( int nPass = 0; nPass < 2; nPass++ )
	{
		bBlocked = false;
		for ( int i = 0; i < nContacts; i++ )
		{
			const float flInto = DotProduct( vecVelocity, contacts[i].vecNormal );
			if ( flInto < 0.0f )
			{
				vecVelocity -= contacts[i].vecNormal * flInto;
				bBlocked = bBlocked || flInto < -1.0f;
			}
		}
	}
	if ( bBlocked )
	{
		vecVelocity.x = vecVelocity.y = 0.0f;
	}
	mv->m_vecVelocity = vecVelocity;
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Moves the hull from vecStart by the horizontal vecPush, as far as it goes.
//			On the ground it can go up a slope or a step to get there; KartStayOnGround
//			takes it down one. tr is the trace that decided how far.
//-----------------------------------------------------------------------------
void CKartGameMovement::KartPushHull( const Vector &vecStart, const Vector &vecPush, trace_t &tr )
{
	TracePlayerBBox( vecStart, vecStart + vecPush, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, tr );
	mv->SetAbsOrigin( tr.endpos );

	if ( tr.fraction == 1.0f || player->GetGroundEntity() == NULL )
		return;

	trace_t trUp, trOver, trDown;
	TracePlayerBBox( vecStart, vecStart + Vector( 0.0f, 0.0f, player->m_Local.m_flStepSize ), PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, trUp );
	TracePlayerBBox( trUp.endpos, trUp.endpos + vecPush, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, trOver );
	if ( trOver.startsolid || trOver.fraction <= tr.fraction )
		return;

	TracePlayerBBox( trOver.endpos, Vector( trOver.endpos.x, trOver.endpos.y, vecStart.z ), PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, trDown );
	if ( trDown.startsolid || ( trDown.fraction < 1.0f && !KartIsRoad( trDown.plane.normal ) ) )
		return;

	mv->SetAbsOrigin( trDown.endpos );
	tr = trOver;
}

//-----------------------------------------------------------------------------
// Purpose: One probe: false if it gets to vecEnd or is stopped by something that is
//			no wall. The contact is for a round probe, not the box the trace needs, so
//			the kart stops as close to a wall whichever way the wall faces.
//-----------------------------------------------------------------------------
bool CKartGameMovement::KartProbe( const Vector &vecStart, const Vector &vecEnd, KartContact_t &contact, trace_t &tr )
{
	static const Vector vecMins( -KART_PROBE_RADIUS, -KART_PROBE_RADIUS, 0.0f );
	static const Vector vecMaxs( KART_PROBE_RADIUS, KART_PROBE_RADIUS, KART_PROBE_HEIGHT );

	CTraceFilterKartProbe filter( player, COLLISION_GROUP_PLAYER_MOVEMENT );
	UTIL_TraceHull( vecStart, vecEnd, vecMins, vecMaxs, PlayerSolidMask(), &filter, &tr );

	if ( tr.fraction == 1.0f || tr.startsolid || fabs( tr.plane.normal.z ) >= KART_WALL_NORMAL_Z
		|| KartIsRoad( tr.plane.normal ) )
		return false;

	const Vector &vecPlane = tr.plane.normal;
	const float flFlat = vecPlane.Length2D();
	const float flCorner = KART_PROBE_RADIUS * ( fabs( vecPlane.x ) + fabs( vecPlane.y ) - flFlat );

	contact.vecNormal.Init( vecPlane.x / flFlat, vecPlane.y / flFlat, 0.0f );
	contact.flDepth = ( DotProduct( tr.endpos - vecEnd, vecPlane ) - flCorner ) / flFlat;
	return contact.flDepth > KART_CONTACT_SLOP;
}

//-----------------------------------------------------------------------------
// Purpose: Probes from the kart's centre to its nose and tail, tilted with the ground.
//			The centre is inside the hull, so a probe can't start behind a wall.
//-----------------------------------------------------------------------------
int CKartGameMovement::KartProbeWalls( const Vector &vecForward, KartContact_t *pContacts, int nContacts )
{
	const Vector vecNormal = KartGroundNormal();
	Vector vecAlong = vecForward;
	Vector vecSide( -vecForward.y, vecForward.x, 0.0f );
	vecAlong.z = -DotProduct( vecNormal, vecAlong ) / vecNormal.z;
	vecSide.z = -DotProduct( vecNormal, vecSide ) / vecNormal.z;

	const Vector vecCenter = mv->GetAbsOrigin() + Vector( 0.0f, 0.0f, player->m_Local.m_flStepSize + KART_PROBE_LIFT );

#ifndef CLIENT_DLL
	// Every fourth tick is plenty to look at. Contacts stay a little longer.
	const bool bDebug = kart_debug_server.GetBool();
	const bool bDraw = bDebug && ( ( gpGlobals->tickcount + player->entindex() ) & 3 ) == 0;
	const Vector vecBoxMins( -KART_PROBE_RADIUS, -KART_PROBE_RADIUS, 0.0f );
	const Vector vecBoxMaxs( KART_PROBE_RADIUS, KART_PROBE_RADIUS, KART_PROBE_HEIGHT );
#endif

	for ( int nEnd = 0; nEnd < 2; nEnd++ )
	{
		const float flReach = ( nEnd == 0 ) ? KART_BODY_NOSE - KART_PROBE_RADIUS : KART_PROBE_RADIUS - KART_BODY_TAIL;
		const Vector vecEnd = vecCenter + vecAlong * flReach;
		Vector vecMiddle = vecEnd;	// how far the middle probe got

		for ( int nSide = 0; nSide < 3; nSide++ )
		{
			// The middle, then the left and the right corner.
			static const float s_flSides[3] = { 0.0f, 1.0f, -1.0f };
			const Vector vecTarget = vecEnd + vecSide * ( s_flSides[nSide] * ( KART_BODY_HALF_WIDTH - KART_PROBE_RADIUS ) );

			trace_t tr;
			KartContact_t contact;
			bool bHit = KartProbe( vecCenter, vecTarget, contact, tr );

			if ( nSide == 0 )
			{
				vecMiddle = tr.endpos;
			}
			else if ( bHit )
			{
				// The corner's way from the centre can cross the end of a wall that the
				// corner only scrapes along the side of. Seen from the middle of the nose
				// it is the side; the shorter way out is the right one. If the corner is
				// clear from there, only the kart's flank is close, which is the hull's.
				trace_t trSide;
				KartContact_t side;
				bHit = KartProbe( vecMiddle, vecTarget, side, trSide );
				if ( bHit && side.flDepth < contact.flDepth )
				{
					contact = side;
					tr = trSide;
				}
			}

			if ( bHit && nContacts < KART_MAX_CONTACTS )
			{
				pContacts[nContacts++] = contact;
				MoveHelper()->AddToTouched( tr, mv->m_vecVelocity );
			}

#ifndef CLIENT_DLL
			if ( bDraw || ( bDebug && bHit ) )
			{
				const float flDuration = bHit ? 0.25f : 4.0f * TICK_INTERVAL;
				const int nRed = bHit ? 255 : 0;
				const int nGreen = bHit ? 0 : 255;
				NDebugOverlay::Line( vecCenter, vecTarget, nRed, nGreen, 0, true, flDuration );
				NDebugOverlay::Box( vecTarget, vecBoxMins, vecBoxMaxs, nRed, nGreen, 0, 0, flDuration );
				if ( bHit )
				{
					NDebugOverlay::Line( vecTarget, vecTarget + contact.vecNormal * 32.0f, 255, 255, 255, true, flDuration );
				}
			}
#endif
		}
	}

	return nContacts;
}

//-----------------------------------------------------------------------------
// Expose our interface. hl2mp's singleton lives here instead of
// hl_gamemovement.cpp (wrapped there in #if !defined( HL2MP )).
//-----------------------------------------------------------------------------
static CKartGameMovement g_GameMovement;
IGameMovement *g_pGameMovement = ( IGameMovement * )&g_GameMovement;

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CGameMovement, IGameMovement, INTERFACENAME_GAMEMOVEMENT, g_GameMovement );
