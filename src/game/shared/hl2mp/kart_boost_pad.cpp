//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Boost pads, on the server and in client prediction. See
//			kart_boost_pad.h.
//
//=============================================================================//

#include "cbase.h"
#include "kart_boost_pad.h"
#include "collisionutils.h"
#include "engine/IEngineTrace.h"

#ifndef CLIENT_DLL
extern ConVar kart_debug_server;
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define KART_SOUND_BOOST_PAD	"Kart.BoostPad"

// The map's pads by slot. The server hands the slots out, the client is told them.
static CKartBoostPad *s_pKartBoostPads[ KART_MAX_BOOST_PADS ];

IMPLEMENT_NETWORKCLASS_ALIASED( KartBoostPad, DT_KartBoostPad )

BEGIN_NETWORK_TABLE( CKartBoostPad, DT_KartBoostPad )
#ifdef CLIENT_DLL
	RecvPropInt( RECVINFO( m_iSlot ) ),
	RecvPropBool( RECVINFO( m_bPredicted ) ),
	RecvPropFloat( RECVINFO( m_flBoostDuration ) ),
	RecvPropFloat( RECVINFO( m_flBoostScale ) ),
	RecvPropFloat( RECVINFO( m_flCooldown ) ),
#else
	// Full precision: the boost has to come out the same on both sides.
	SendPropInt( SENDINFO( m_iSlot ), 8 ),
	SendPropBool( SENDINFO( m_bPredicted ) ),
	SendPropFloat( SENDINFO( m_flBoostDuration ), -1, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flBoostScale ), -1, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flCooldown ), -1, SPROP_NOSCALE ),
#endif
END_NETWORK_TABLE()

CKartBoostPad::CKartBoostPad()
{
	m_iSlot = -1;
	m_bPredicted = false;
	m_flBoostDuration = 1.0f;
	m_flBoostScale = 1.4f;
	m_flCooldown = 1.0f;
}

CKartBoostPad::~CKartBoostPad()
{
	for ( int i = 0; i < KART_MAX_BOOST_PADS; i++ )
	{
		if ( s_pKartBoostPads[i] == this )
		{
			s_pKartBoostPads[i] = NULL;
		}
	}
}

CKartBoostPad *CKartBoostPad::GetPad( int iSlot )
{
	Assert( iSlot >= 0 && iSlot < KART_MAX_BOOST_PADS );
	return s_pKartBoostPads[iSlot];
}

//-----------------------------------------------------------------------------
// Purpose: Tested against the brush itself, like CBaseTrigger::PointIsWithin,
//			so a pad can have any shape. Enable, Disable and Toggle flip the
//			trigger flag, which is networked with the collision state.
//-----------------------------------------------------------------------------
bool CKartBoostPad::IsTouchingHull( const Vector &vecOrigin, const Vector &vecMins, const Vector &vecMaxs )
{
	if ( !IsSolidFlagSet( FSOLID_TRIGGER ) )
		return false;

	Vector vecPadMins, vecPadMaxs;
	CollisionProp()->WorldSpaceAABB( &vecPadMins, &vecPadMaxs );
	if ( !IsBoxIntersectingBox( vecOrigin + vecMins, vecOrigin + vecMaxs, vecPadMins, vecPadMaxs ) )
		return false;

	Ray_t ray;
	trace_t tr;
	ray.Init( vecOrigin, vecOrigin, vecMins, vecMaxs );
	enginetrace->ClipRayToCollideable( ray, MASK_ALL, CollisionProp(), &tr );
	return tr.startsolid;
}

//-----------------------------------------------------------------------------
// Purpose: Called from the kart movement, on the command that boosted the kart.
//			The sound comes from the kart: a brush entity's origin is often the
//			world origin. A driver whose client predicted the boost has played it
//			already (the first time it predicted the command, never on a
//			re-prediction), so the server sends it to everyone else.
//-----------------------------------------------------------------------------
void CKartBoostPad::OnKartBoosted( CHL2MP_Player *pKart )
{
	CPASAttenuationFilter filter( pKart, KART_SOUND_BOOST_PAD );

#ifdef CLIENT_DLL
	filter.UsePredictionRules();
	pKart->EmitSound( filter, pKart->entindex(), KART_SOUND_BOOST_PAD );
#else
	// Not UsePredictionRules: that goes by cl_predictweapons, movement by cl_predict.
	if ( IsPredicted() && !pKart->IsFakeClient() && Q_atoi( engine->GetClientConVarValue( pKart->entindex(), "cl_predict" ) ) != 0 )
	{
		filter.RemoveRecipient( pKart );
	}
	pKart->EmitSound( filter, pKart->entindex(), KART_SOUND_BOOST_PAD );

	m_OnBoost.FireOutput( pKart, this );

	if ( kart_debug_server.GetBool() )
	{
		Msg( "[kart] %s boosted by a kart_boost_pad at %.2f (%.2f s, x%.2f)\n", pKart->GetPlayerName(), gpGlobals->curtime, GetBoostDuration(), GetBoostScale() );
	}
#endif
}

#ifdef CLIENT_DLL

void C_KartBoostPad::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );

	if ( updateType == DATA_UPDATE_CREATED && m_iSlot >= 0 && m_iSlot < KART_MAX_BOOST_PADS )
	{
		s_pKartBoostPads[m_iSlot] = this;
	}
}

#else

LINK_ENTITY_TO_CLASS( kart_boost_pad, CKartBoostPad );

BEGIN_DATADESC( CKartBoostPad )
	DEFINE_KEYFIELD( m_flBoostDuration, FIELD_FLOAT, "boost_duration" ),
	DEFINE_KEYFIELD( m_flBoostScale, FIELD_FLOAT, "boost_scale" ),
	DEFINE_KEYFIELD( m_flCooldown, FIELD_FLOAT, "cooldown" ),
	DEFINE_OUTPUT( m_OnBoost, "OnBoost" ),
END_DATADESC()

void CKartBoostPad::Precache( void )
{
	BaseClass::Precache();

	PrecacheScriptSound( KART_SOUND_BOOST_PAD );
}

void CKartBoostPad::Spawn( void )
{
	Precache();

	// Only players pass; the kart movement narrows that down to karts.
	AddSpawnFlags( SF_TRIGGER_ALLOW_CLIENTS );

	BaseClass::Spawn();

	InitTrigger();

	// The client has no filter entities and no spawn flags. Of the flags, only
	// "in vehicles" can turn a human's kart away: it is not a vehicle.
	m_bPredicted = ( m_iFilterName == NULL_STRING && !HasSpawnFlags( SF_TRIGGER_ONLY_CLIENTS_IN_VEHICLES ) );

	for ( int i = 0; i < KART_MAX_BOOST_PADS && m_iSlot < 0; i++ )
	{
		if ( !s_pKartBoostPads[i] )
		{
			s_pKartBoostPads[i] = this;
			m_iSlot = i;
		}
	}

	if ( m_iSlot < 0 )
	{
		const Vector vecCenter = WorldSpaceCenter();
		Warning( "[kart] More than %d kart_boost_pad entities: the one at %.0f %.0f %.0f won't boost.\n", KART_MAX_BOOST_PADS, vecCenter.x, vecCenter.y, vecCenter.z );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Every client needs every pad to predict it; an invisible brush would
//			not be sent by default.
//-----------------------------------------------------------------------------
int CKartBoostPad::UpdateTransmitState( void )
{
	return SetTransmitState( FL_EDICT_ALWAYS );
}

#endif // CLIENT_DLL
