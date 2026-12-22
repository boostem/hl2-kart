//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: kart_boost_pad, a brush trigger on the road. A kart entering it gets
//			a boost (KartGiveBoost) and the pad fires OnBoost. Each kart then
//			waits "cooldown" seconds before the same pad boosts it again, and
//			only entering the pad counts, so a kart sitting on it is not boosted
//			again.
//
//			The boost is predicted: the pad's brush and settings are networked,
//			and CKartGameMovement::KartTouchBoostPads tests the kart against
//			every pad at the end of each command, on the server and in client
//			prediction. Which pads a kart is in and when each may boost it again
//			are predicted fields on the player, indexed by the pad's slot.
//
//=============================================================================//

#ifndef KART_BOOST_PAD_H
#define KART_BOOST_PAD_H
#ifdef _WIN32
#pragma once
#endif

#include "kart_shareddefs.h"

#ifdef CLIENT_DLL
#include "hl2mp/c_hl2mp_player.h"
#else
#include "hl2mp/hl2mp_player.h"
#include "triggers.h"
#endif

#ifdef CLIENT_DLL
#define CKartBoostPad		C_KartBoostPad
#define CKartBoostPadBase	C_BaseEntity
#else
#define CKartBoostPadBase	CBaseTrigger
#endif

class CKartBoostPad : public CKartBoostPadBase
{
	DECLARE_CLASS( CKartBoostPad, CKartBoostPadBase );

public:
	DECLARE_NETWORKCLASS();

	CKartBoostPad();
	virtual ~CKartBoostPad();

	// The pad in a slot (0 to KART_MAX_BOOST_PADS - 1), NULL when there is none.
	static CKartBoostPad *GetPad( int iSlot );

	// False for a pad only the server can judge (it has a filter entity): the
	// client doesn't boost its kart and gets the boost from the server.
	bool IsPredicted( void ) const { return m_bPredicted; }

	// Whether a kart's hull at vecOrigin is in the pad's brush. Never when the pad is disabled.
	bool IsTouchingHull( const Vector &vecOrigin, const Vector &vecMins, const Vector &vecMaxs );

	float GetBoostDuration( void ) const { return m_flBoostDuration; }
	float GetBoostScale( void ) const { return m_flBoostScale; }
	float GetCooldown( void ) const { return MAX( m_flCooldown, 0.0f ); }

	// The pad just boosted pKart: the sound, and on the server the output.
	void OnKartBoosted( CHL2MP_Player *pKart );

#ifdef CLIENT_DLL
	virtual void OnDataChanged( DataUpdateType_t updateType );
#else
	DECLARE_DATADESC();

	virtual void Precache( void );
	virtual void Spawn( void );
	virtual int UpdateTransmitState( void );
#endif

private:
	CNetworkVar( int, m_iSlot );		// -1 when the map has too many pads
	CNetworkVar( bool, m_bPredicted );
	CNetworkVar( float, m_flBoostDuration );
	CNetworkVar( float, m_flBoostScale );
	CNetworkVar( float, m_flCooldown );

#ifndef CLIENT_DLL
	// Fired on each boost; the activator is the kart.
	COutputEvent m_OnBoost;
#endif
};

#endif // KART_BOOST_PAD_H
