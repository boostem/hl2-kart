//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Kart to kart contact: karts that touch bump apart instead of blocking
//			each other.
//
//			The kart movement passes through other karts (CTraceFilterKartMove), so
//			nothing here can lock two karts together or hold one against a wall.
//			Once a tick, after every player has moved, each pair that touches gets
//			one velocity exchange along the contact normal: whatever it takes for
//			them to part at kart_bump_kart_push plus kart_bump_kart_restitution of
//			the speed they met at. It is a target, not a push added every tick, so
//			karts that stay in touch don't build up speed.
//
//			Each kart takes the other one's share of the weight: its speed, doubled
//			while boosting. So a faster or boosting kart wins the exchange.
//
//			Server only, a velocity impulse like an item hit: the client predicts
//			the slide it causes, not the contact itself, because it only knows where
//			the other kart was a moment ago.
//
//=============================================================================//

#include "cbase.h"
#include "hl2mp_player.h"
#include "kart_shareddefs.h"
#include "igamesystem.h"
#include "recipientfilter.h"
#include "shake.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar kart_debug_server;

// A kart touches with a capsule along its heading: as wide as its body, and just
// short of the 96 units between two rows of a starting grid, so a full grid
// doesn't burst apart at the start. The nose and tail give way a little.
#define KART_CONTACT_RADIUS			35.0f
#define KART_CONTACT_HALF_SPINE		12.5f

// Closing speeds, in units per second: under the first a bump makes no sound or
// shake, at the second the shake is at its strongest.
#define KART_CONTACT_QUIET_SPEED	50.0f
#define KART_CONTACT_HARD_SPEED		500.0f

#define KART_CONTACT_SHAKE_MIN		1.0f	// units the camera moves
#define KART_CONTACT_SHAKE_MAX		4.0f
#define KART_CONTACT_SHAKE_FREQ		40.0f
#define KART_CONTACT_SHAKE_TIME		0.35f

//-----------------------------------------------------------------------------
// A kart that others can bump into: a live one on the track.
//-----------------------------------------------------------------------------
static bool KartContact_IsSolid( CHL2MP_Player *pKart )
{
	return pKart && pKart->IsInKart() && pKart->IsAlive() && !pKart->IsObserver() && pKart->GetMoveType() == MOVETYPE_WALK;
}

// How hard the kart is to push.
static float KartContact_Weight( CHL2MP_Player *pKart )
{
	const float flSpeed = pKart->GetAbsVelocity().Length2D() / MAX( kart_max_speed.GetFloat(), 1.0f );
	return ( 0.5f + MIN( flSpeed, 1.5f ) ) * ( pKart->IsKartBoosting() ? 2.0f : 1.0f );
}

//-----------------------------------------------------------------------------
// Purpose: Whether two karts touch, and the contact normal: unit, horizontal, from
//			A to B between the closest points of their spines.
//-----------------------------------------------------------------------------
static bool KartContact_Touch( CHL2MP_Player *pA, CHL2MP_Player *pB, Vector &vecNormal )
{
	Vector vecDelta = pB->GetAbsOrigin() - pA->GetAbsOrigin();
	if ( fabs( vecDelta.z ) >= KART_HULL_MAX.z )
		return false;
	vecDelta.z = 0.0f;

	const float flReach = 2.0f * KART_CONTACT_RADIUS;
	if ( vecDelta.LengthSqr() >= Square( flReach + 2.0f * KART_CONTACT_HALF_SPINE ) )
		return false;

	Vector vecDirA, vecDirB;
	AngleVectors( QAngle( 0.0f, pA->GetKartYaw(), 0.0f ), &vecDirA );
	AngleVectors( QAngle( 0.0f, pB->GetKartYaw(), 0.0f ), &vecDirB );

	// The closest points: s along A's spine, t along B's. Alternating between the
	// two converges in a few steps on spines this short.
	float s = 0.0f, t = 0.0f;
	for ( int i = 0; i < 4; i++ )
	{
		s = clamp( DotProduct( vecDelta + vecDirB * t, vecDirA ), -KART_CONTACT_HALF_SPINE, KART_CONTACT_HALF_SPINE );
		t = clamp( DotProduct( vecDirA * s - vecDelta, vecDirB ), -KART_CONTACT_HALF_SPINE, KART_CONTACT_HALF_SPINE );
	}

	vecNormal = vecDelta + vecDirB * t - vecDirA * s;
	const float flDist = VectorNormalize( vecNormal );
	if ( flDist >= flReach )
		return false;

	if ( flDist < 1.0f )
	{
		// Right inside each other (a respawn): part sideways.
		vecNormal.Init( vecDirA.y, -vecDirA.x, 0.0f );
	}
	return true;
}

static void KartContact_Shake( CHL2MP_Player *pKart, float flClosing )
{
	if ( pKart->IsFakeClient() )
		return;

	// To this driver only: UTIL_ScreenShake would shake everyone close by.
	CSingleUserRecipientFilter user( pKart );
	user.MakeReliable();
	UserMessageBegin( user, "Shake" );
		WRITE_BYTE( SHAKE_START );
		WRITE_FLOAT( RemapValClamped( flClosing, KART_CONTACT_QUIET_SPEED, KART_CONTACT_HARD_SPEED, KART_CONTACT_SHAKE_MIN, KART_CONTACT_SHAKE_MAX ) );
		WRITE_FLOAT( KART_CONTACT_SHAKE_FREQ );
		WRITE_FLOAT( KART_CONTACT_SHAKE_TIME );
	MessageEnd();
}

//-----------------------------------------------------------------------------
// Purpose: Bumps two touching karts apart.
//-----------------------------------------------------------------------------
static void KartContact_Bump( CHL2MP_Player *pA, CHL2MP_Player *pB, const Vector &vecNormal )
{
	// A kart held in place (after a respawn) doesn't budge; the other one does.
	const bool bHeldA = ( pA->GetFlags() & FL_FROZEN ) != 0;
	const bool bHeldB = ( pB->GetFlags() & FL_FROZEN ) != 0;
	if ( bHeldA && bHeldB )
		return;

	const float flClosing = DotProduct( pA->GetAbsVelocity() - pB->GetAbsVelocity(), vecNormal );
	const float flPart = kart_bump_kart_push.GetFloat() + kart_bump_kart_restitution.GetFloat() * MAX( flClosing, 0.0f );
	const float flChange = flPart + flClosing;
	if ( flChange <= 0.0f )
		return;		// already parting fast enough

	const float flWeightA = KartContact_Weight( pA );
	const float flWeightB = KartContact_Weight( pB );
	const float flShareA = bHeldA ? 0.0f : ( bHeldB ? 1.0f : flWeightB / ( flWeightA + flWeightB ) );

	pA->KartApplyBump( vecNormal * ( -flChange * flShareA ) );
	pB->KartApplyBump( vecNormal * ( flChange * ( 1.0f - flShareA ) ) );

	if ( flClosing < KART_CONTACT_QUIET_SPEED || pA->GetKartBumpCooldown() > 0.0f || pB->GetKartBumpCooldown() > 0.0f )
		return;

	pA->StartKartBumpCooldown();
	pB->StartKartBumpCooldown();
	pA->EmitSound( "Kart.Impact" );
	KartContact_Shake( pA, flClosing );
	KartContact_Shake( pB, flClosing );

	if ( kart_debug_server.GetBool() )
	{
		Msg( "[kart] %s and %s bumped at %.0f u/s, speeds now %.0f and %.0f\n", pA->GetPlayerName(), pB->GetPlayerName(),
			flClosing, pA->GetKartSpeed(), pB->GetKartSpeed() );
	}
}

//-----------------------------------------------------------------------------
// Checks every pair of karts once a tick, after all of them have moved.
//-----------------------------------------------------------------------------
class CKartContactSystem : public CAutoGameSystemPerFrame
{
public:
	CKartContactSystem() : CAutoGameSystemPerFrame( "CKartContactSystem" ) {}

	virtual void FrameUpdatePostEntityThink( void )
	{
		if ( engine->IsPaused() )
			return;

		CHL2MP_Player *pKarts[MAX_PLAYERS];
		int nKarts = 0;
		for ( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			CHL2MP_Player *pKart = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
			if ( KartContact_IsSolid( pKart ) )
			{
				pKarts[nKarts++] = pKart;
			}
		}

		for ( int a = 0; a < nKarts; a++ )
		{
			for ( int b = a + 1; b < nKarts; b++ )
			{
				Vector vecNormal;
				if ( KartContact_Touch( pKarts[a], pKarts[b], vecNormal ) )
				{
					KartContact_Bump( pKarts[a], pKarts[b], vecNormal );
				}
			}
		}
	}
};

static CKartContactSystem g_KartContactSystem;
