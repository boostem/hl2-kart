//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Client-predicted kart movement. In kart mode the player entity is
//			the kart, and this replaces walking with a heading + speed model
//			that runs identically on the server and in client prediction.
//
//			The whole point is determinism: every input comes from the usercmd
//			(forwardmove / sidemove, analog) and every piece of state is a
//			predicted player field (m_flKartSpeed, m_flKartYaw, ...) or shared
//			replicated convar. The client never integrates the heading outside
//			this code; it only feeds the predicted yaw back as the view angle so
//			the mouse has no effect.
//
//=============================================================================//

#ifndef KART_GAMEMOVEMENT_H
#define KART_GAMEMOVEMENT_H
#ifdef _WIN32
#pragma once
#endif

#include "hl_gamemovement.h"

#ifdef CLIENT_DLL
#include "hl2mp/c_hl2mp_player.h"
#else
#include "hl2mp/hl2mp_player.h"
#endif

struct KartContact_t;

//-----------------------------------------------------------------------------
// Purpose: hl2mp's game movement: stock HL2 movement unless the player is a
//			kart, then the kart model below.
//-----------------------------------------------------------------------------
class CKartGameMovement : public CHL2GameMovement
{
	typedef CHL2GameMovement BaseClass;
public:

	CKartGameMovement();

	virtual void	PlayerMove( void ) OVERRIDE;

	// Karts don't block each other's moves: the server bumps them apart
	// (kart_contact.cpp).
	virtual void	TracePlayerBBox( const Vector &start, const Vector &end, unsigned int fMask, int collisionGroup, trace_t &pm ) OVERRIDE;
	virtual void	TryTouchGround( const Vector &start, const Vector &end, const Vector &mins, const Vector &maxs, unsigned int fMask, int collisionGroup, trace_t &pm ) OVERRIDE;
	virtual CBaseHandle	TestPlayerPosition( const Vector &pos, int collisionGroup, trace_t &pm ) OVERRIDE;

protected:

	// True while the current player should drive the kart model instead of walking.
	bool			ShouldKartMove( void ) const;

	// Kart replacement for CGameMovement::PlayerMove().
	void			KartPlayerMove( void );

	// One tick of kart physics: speed and heading from the usercmd, then the move.
	void			KartMove( void );

	// The speed after one tick of throttle, signed (negative is reversing).
	// flScrub is the fraction of the top speed lost to a hard turn.
	float			KartUpdateSpeed( float flSpeed, float flThrottle, bool bOffroad, float flScrub, float flFrametime );

	// True while the off-road penalty applies this tick.
	bool			KartIsOffroad( bool bOnGround );

	// Moves the applied steering one tick toward the input.
	void			KartUpdateSteer( float flInput, float flFrametime );

	// How fast the velocity turns toward the heading (fraction per second) for a speed.
	static float	KartGrip( float flSpeed );

	// Slipstream charge and bonus for one tick. bAllowed is false for a kart that
	// is frozen or hit, which loses both.
	void			KartUpdateDraft( bool bAllowed, float flFrametime );

#ifndef CLIENT_DLL
	// The kart whose slipstream the current player is in, NULL when in none.
	CHL2MP_Player	*KartFindDraftLeader( void );
#endif

	// Hop and drift state for one tick: starts a hop (which takes the kart off
	// the ground, so bOnGround can change), enters, keeps or ends the drift and
	// eases the drift blend in or out.
	void			KartUpdateHopAndDrift( float flSpeed, float flSteer, bool bJumpHeld, bool bJumpPressed, bool &bOnGround, float flFrametime );

	// Mini-turbo tier (0-3) for a drift charge.
	static int		KartTurboTier( float flCharge );

	// Gives the boost for releasing a drift at a mini-turbo tier (none for 0).
	void			KartReleaseTurbo( int nTier );

	// Boosts the kart for each boost pad it has entered since the last command.
	void			KartTouchBoostPads( void );

	// Signed steering rate (degrees per second) for a speed.
	static float	KartTurnRate( float flSpeed, bool bOnGround );

	// Upward speed for a kart that just left the ground it stood on at vecStart.
	float			KartLaunchSpeed( const Vector &vecStart );

	// Normal of the ground the kart stands on, (0,0,1) in the air.
	Vector			KartGroundNormal( void );

	// Keeps the nose, the tail and the sides out of walls, after the hull's move. True if it moved the kart.
	bool			KartCollideBody( float flYaw );

	// The contacts of the kart's body with walls (probe traces), for a kart at the
	// current origin. It adds to pContacts and returns the new count.
	int				KartProbeWalls( const Vector &vecForward, KartContact_t *pContacts, int nContacts );
	bool			KartProbe( const Vector &vecStart, const Vector &vecEnd, KartContact_t &contact, trace_t &tr );

	// Moves the kart out of any wall. False, with the kart where it was, if there is
	// no room.
	bool			KartPushOut( const Vector &vecForward );

	// Sweeps the hull from vecStart by vecPush, over a step if it has to.
	void			KartPushHull( const Vector &vecStart, const Vector &vecPush, trace_t &tr );

	// The kart's forward direction (unit, horizontal) for a heading.
	static Vector	KartForward( float flYaw );

	CHL2MP_Player	*GetKartPlayer( void ) const { return static_cast< CHL2MP_Player * >( player ); }
};

#endif // KART_GAMEMOVEMENT_H
