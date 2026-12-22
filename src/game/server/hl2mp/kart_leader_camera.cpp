//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: kart_leader_camera: a point_camera that chases the race leader, for
//			func_monitor screens. When the lead changes it glides to the new
//			leader, or cuts when that is far away; when nobody races it sits
//			where the mapper placed it.
//
//			It only moves while a client has a screen showing it in its PVS, and
//			the client (c_kart_leader_camera.cpp) only draws its view while a
//			screen is in sight.
//
//=============================================================================//

#include "cbase.h"
#include "point_camera.h"
#include "hl2mp_player.h"
#include "hl2mp_gamerules.h"
#include "kart_shareddefs.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar kart_debug_server;

// Seconds between checks for a viewer and a race while there is nothing to follow.
#define KART_LEADER_CAMERA_IDLE_INTERVAL	0.1f

// How fast the camera swings round behind a turning kart (1/s).
#define KART_LEADER_CAMERA_YAW_RATE			6.0f

// A kart that moves further than this in one tick was teleported: cut.
#define KART_LEADER_CAMERA_TELEPORT_DIST	256.0f

// Half size of the box kept clear of walls around the camera.
#define KART_LEADER_CAMERA_HULL				8.0f

class CKartLeaderCamera : public CPointCamera
{
public:
	DECLARE_CLASS( CKartLeaderCamera, CPointCamera );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CKartLeaderCamera();

	virtual void Spawn( void );

private:
	void FollowThink( void );

	bool IsWatched( void ) const;
	static bool CanFollow( CHL2MP_Player *pPlayer );
	CHL2MP_Player *PickTarget( void );
	void GetChasePose( CHL2MP_Player *pTarget, Vector &vecOrigin, QAngle &angView ) const;
	void ReturnHome( void );

	float m_flChaseDistance;
	float m_flChaseHeight;
	float m_flChaseSide;
	float m_flLookHeight;
	float m_flBlendTime;
	float m_flCutDistance;
	float m_flHoldTime;

	// Where the mapper placed it, relative to its parent if it has one.
	Vector m_vecHome;
	QAngle m_angHome;

	CHandle< CHL2MP_Player > m_hTarget;		// the kart followed; NULL at home
	CHandle< CHL2MP_Player > m_hCandidate;	// the new leader, until it has led for hold_time
	float m_flCandidateSince;

	Vector m_vecLastTarget;		// the target's position last tick
	float m_flYaw;				// smoothed kart yaw

	// On a change of leader: the old pose relative to the new one, faded out
	// over blend_time.
	float m_flBlendStart;
	Vector m_vecBlend;
	QAngle m_angBlend;
};

LINK_ENTITY_TO_CLASS( kart_leader_camera, CKartLeaderCamera );

IMPLEMENT_SERVERCLASS_ST( CKartLeaderCamera, DT_KartLeaderCamera )
END_SEND_TABLE()

BEGIN_DATADESC( CKartLeaderCamera )
	DEFINE_KEYFIELD( m_flChaseDistance, FIELD_FLOAT, "chase_distance" ),
	DEFINE_KEYFIELD( m_flChaseHeight, FIELD_FLOAT, "chase_height" ),
	DEFINE_KEYFIELD( m_flChaseSide, FIELD_FLOAT, "chase_side" ),
	DEFINE_KEYFIELD( m_flLookHeight, FIELD_FLOAT, "look_height" ),
	DEFINE_KEYFIELD( m_flBlendTime, FIELD_FLOAT, "blend_time" ),
	DEFINE_KEYFIELD( m_flCutDistance, FIELD_FLOAT, "cut_distance" ),
	DEFINE_KEYFIELD( m_flHoldTime, FIELD_FLOAT, "hold_time" ),

	DEFINE_THINKFUNC( FollowThink ),
END_DATADESC()

static const char *s_pszFollowContext = "KartLeaderCameraFollow";

CKartLeaderCamera::CKartLeaderCamera()
{
	m_flChaseDistance = 220.0f;
	m_flChaseHeight = 100.0f;
	m_flChaseSide = 0.0f;
	m_flLookHeight = 32.0f;
	m_flBlendTime = 0.75f;
	m_flCutDistance = 1024.0f;
	m_flHoldTime = 1.0f;

	m_vecHome.Init();
	m_angHome.Init();
	m_flCandidateSince = 0.0f;
	m_vecLastTarget.Init();
	m_flYaw = 0.0f;
	m_flBlendStart = -1.0f;
	m_vecBlend.Init();
	m_angBlend.Init();
}

void CKartLeaderCamera::Spawn( void )
{
	BaseClass::Spawn();

	m_vecHome = GetLocalOrigin();
	m_angHome = GetLocalAngles();

	// A context of its own: the base class thinks for ChangeFOV.
	SetContextThink( &CKartLeaderCamera::FollowThink, gpGlobals->curtime + KART_LEADER_CAMERA_IDLE_INTERVAL, s_pszFollowContext );
}

//-----------------------------------------------------------------------------
// Purpose: Somebody is sent this camera: a screen linked to it is in their PVS
//			(PointCameraSetupVisibility). Bots get no snapshots, so their bits
//			are never updated; SourceTV records everything.
//-----------------------------------------------------------------------------
bool CKartLeaderCamera::IsWatched( void ) const
{
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *pPlayer = UTIL_PlayerByIndex( i );
		if ( !pPlayer || !pPlayer->IsConnected() || ( pPlayer->IsFakeClient() && !pPlayer->IsHLTV() ) )
			continue;

		if ( IsTransmittedToPlayer( i ) )
			return true;
	}

	return false;
}

bool CKartLeaderCamera::CanFollow( CHL2MP_Player *pPlayer )
{
	return pPlayer && pPlayer->IsConnected() && pPlayer->IsInKart() && pPlayer->IsAlive() && !pPlayer->IsObserver()
		&& pPlayer->GetKartRacePosition() > 0;
}

//-----------------------------------------------------------------------------
// Purpose: The race leader, or NULL when nobody races. Two karts swapping the
//			lead don't throw the camera about: a new leader has to stay ahead
//			for hold_time, unless the old one is gone.
//-----------------------------------------------------------------------------
CHL2MP_Player *CKartLeaderCamera::PickTarget( void )
{
	if ( !HL2MPRules() || !HL2MPRules()->IsKartRaceRunning() )
		return NULL;

	CHL2MP_Player *pLeader = HL2MPRules()->GetKartLeader();
	if ( !CanFollow( pLeader ) )
		return NULL;

	CHL2MP_Player *pTarget = m_hTarget.Get();
	if ( pLeader == pTarget || !CanFollow( pTarget ) )
	{
		m_hCandidate = NULL;
		return pLeader;
	}

	if ( m_hCandidate.Get() != pLeader )
	{
		m_hCandidate = pLeader;
		m_flCandidateSince = gpGlobals->curtime;
	}

	if ( gpGlobals->curtime - m_flCandidateSince < m_flHoldTime )
		return pTarget;

	m_hCandidate = NULL;
	return pLeader;
}

void CKartLeaderCamera::GetChasePose( CHL2MP_Player *pTarget, Vector &vecOrigin, QAngle &angView ) const
{
	Vector vecForward, vecRight;
	AngleVectors( QAngle( 0, m_flYaw, 0 ), &vecForward, &vecRight, NULL );

	const Vector vecFocus = pTarget->GetAbsOrigin() + Vector( 0, 0, m_flLookHeight );
	const Vector vecWanted = pTarget->GetAbsOrigin() - vecForward * m_flChaseDistance + vecRight * m_flChaseSide + Vector( 0, 0, m_flChaseHeight );

	// Not through walls.
	const Vector vecHull( KART_LEADER_CAMERA_HULL, KART_LEADER_CAMERA_HULL, KART_LEADER_CAMERA_HULL );
	trace_t tr;
	UTIL_TraceHull( vecFocus, vecWanted, -vecHull, vecHull, MASK_SOLID_BRUSHONLY, pTarget, COLLISION_GROUP_NONE, &tr );
	vecOrigin = tr.startsolid ? vecWanted : tr.endpos;

	Vector vecLook = vecFocus - vecOrigin;
	if ( vecLook.LengthSqr() < 1.0f )
	{
		vecLook = vecForward;
	}
	VectorAngles( vecLook, angView );
}

void CKartLeaderCamera::ReturnHome( void )
{
	m_hCandidate = NULL;
	if ( !m_hTarget.Get() && GetLocalOrigin() == m_vecHome && GetLocalAngles() == m_angHome )
		return;

	m_hTarget = NULL;
	IncrementInterpolationFrame();
	SetLocalOrigin( m_vecHome );
	SetLocalAngles( m_angHome );
	SetSimulationTime( gpGlobals->curtime );

	if ( kart_debug_server.GetBool() )
	{
		Msg( "[kart] %s back to its placed position at %.2f\n", GetDebugName(), gpGlobals->curtime );
	}
}

void CKartLeaderCamera::FollowThink( void )
{
	SetNextThink( gpGlobals->curtime + KART_LEADER_CAMERA_IDLE_INTERVAL, s_pszFollowContext );

	if ( !IsOn() || !IsWatched() )
	{
		// Whoever looks next gets a clean cut to the leader.
		m_hTarget = NULL;
		m_hCandidate = NULL;
		return;
	}

	CHL2MP_Player *pOld = m_hTarget.Get();
	CHL2MP_Player *pTarget = PickTarget();
	if ( !pTarget )
	{
		ReturnHome();
		return;
	}

	// Every tick while following.
	SetNextThink( gpGlobals->curtime, s_pszFollowContext );

	const Vector vecTarget = pTarget->GetAbsOrigin();
	const float flKartYaw = pTarget->GetKartYaw();
	bool bCut = !pOld;
	Vector vecOrigin;
	QAngle angView;

	if ( pTarget != pOld )
	{
		m_hTarget = pTarget;
		m_flYaw = flKartYaw;
		GetChasePose( pTarget, vecOrigin, angView );

		m_vecBlend = GetAbsOrigin() - vecOrigin;
		for ( int i = 0; i < 3; i++ )
		{
			m_angBlend[i] = AngleDiff( GetAbsAngles()[i], angView[i] );
		}

		if ( m_flBlendTime <= 0.0f || m_vecBlend.Length() > m_flCutDistance )
		{
			bCut = true;
		}
		m_flBlendStart = bCut ? -1.0f : gpGlobals->curtime;

		if ( kart_debug_server.GetBool() )
		{
			Msg( "[kart] %s %s to %s at %.2f\n", GetDebugName(), bCut ? "cuts" : "glides", pTarget->GetPlayerName(), gpGlobals->curtime );
		}
	}
	else
	{
		if ( ( vecTarget - m_vecLastTarget ).Length() > KART_LEADER_CAMERA_TELEPORT_DIST )
		{
			// Respawned at a checkpoint.
			bCut = true;
			m_flBlendStart = -1.0f;
			m_flYaw = flKartYaw;
		}
		else
		{
			m_flYaw = AngleNormalize( m_flYaw + AngleDiff( flKartYaw, m_flYaw ) * ( 1.0f - expf( -KART_LEADER_CAMERA_YAW_RATE * TICK_INTERVAL ) ) );
		}
		GetChasePose( pTarget, vecOrigin, angView );
	}
	m_vecLastTarget = vecTarget;

	if ( m_flBlendStart >= 0.0f )
	{
		float flLeft = 1.0f - ( gpGlobals->curtime - m_flBlendStart ) / m_flBlendTime;
		if ( flLeft <= 0.0f )
		{
			m_flBlendStart = -1.0f;
		}
		else
		{
			flLeft = SimpleSpline( flLeft );
			vecOrigin += m_vecBlend * flLeft;
			angView += m_angBlend * flLeft;
		}
	}

	if ( bCut )
	{
		// No smoothing across the jump on the clients.
		IncrementInterpolationFrame();
	}

	SetAbsOrigin( vecOrigin );
	SetAbsAngles( angView );
	SetSimulationTime( gpGlobals->curtime );
}
