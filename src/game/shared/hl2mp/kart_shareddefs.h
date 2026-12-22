//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Shared kart-mode definitions: the replicated master switch, the kart
//			collision hull and eye position, and the kart models.
//
//			The player entity IS the kart. There is no prop_vehicle and no
//			vehicle controller: the player keeps its own (predicted) movement,
//			swaps its model for the kart and uses the kart hull below.
//
//=============================================================================//

#ifndef KART_SHAREDDEFS_H
#define KART_SHAREDDEFS_H
#ifdef _WIN32
#pragma once
#endif

#include "convar.h"
#include "mathlib/vector.h"
#include "shareddefs.h"

// Master switch. Replicated so the client's view vectors and prediction agree
// with the server. Players latch it at spawn (CHL2MP_Player::m_bKartMode):
// change it and respawn to switch between kart and stock deathmatch.
extern ConVar kart_enabled;

// The kart model's path (KART_DEFAULT_MODEL by default) for players who haven't
// picked a kart with cl_kart_model. Replicated; players take it at spawn, like
// kart_enabled.
extern ConVar kart_model;

// Karts needed before a race starts (kart_race_flow.cpp). Replicated for the
// HUD's "WAITING FOR PLAYERS (n/m)".
extern ConVar kart_min_players;

// Kart movement tuning, read by CKartGameMovement on both sides. Replicated so
// prediction matches the server; not cheats, so cfg/kart_tuning.cfg can set them.
extern ConVar kart_max_speed;
extern ConVar kart_accel;
extern ConVar kart_accel_low;
extern ConVar kart_accel_low_threshold;
extern ConVar kart_brake_decel;
extern ConVar kart_reverse_speed;
extern ConVar kart_reverse_accel;
extern ConVar kart_reverse_delay;
extern ConVar kart_coast_decel;
extern ConVar kart_turn_rate_low;
extern ConVar kart_turn_rate_high;
extern ConVar kart_turn_min_speed;
extern ConVar kart_input_deadzone;
extern ConVar kart_steer_curve;
extern ConVar kart_steer_ramp;
extern ConVar kart_steer_return;
extern ConVar kart_grip;
extern ConVar kart_grip_high_speed;
extern ConVar kart_turn_scrub;
extern ConVar kart_air_turn_scale;
extern ConVar kart_air_control;
extern ConVar kart_slope_gravity;
extern ConVar kart_slope_top_speed;
extern ConVar kart_crest_speed;
extern ConVar kart_bank_normal;
extern ConVar kart_bank_min_speed;
extern ConVar kart_bump_threshold;
extern ConVar kart_bump_restitution;
extern ConVar kart_bump_cooldown;
extern ConVar kart_bump_kart_push;
extern ConVar kart_bump_kart_restitution;
extern ConVar kart_bump_kart_decay;
extern ConVar kart_hop_velocity;
extern ConVar kart_drift_min_speed;
extern ConVar kart_drift_min_steer;
extern ConVar kart_drift_slip_angle;
extern ConVar kart_drift_turn_min;
extern ConVar kart_drift_turn_max;
extern ConVar kart_drift_slip_rate;
extern ConVar kart_turbo_charge_min;
extern ConVar kart_turbo_charge_max;
extern ConVar kart_turbo_tier1_time;
extern ConVar kart_turbo_tier2_time;
extern ConVar kart_turbo_tier3_time;
extern ConVar kart_turbo_tier1_duration;
extern ConVar kart_turbo_tier2_duration;
extern ConVar kart_turbo_tier3_duration;
extern ConVar kart_boost_scale;
extern ConVar kart_boost_decay;
extern ConVar kart_draft_bonus;
extern ConVar kart_draft_range_min;
extern ConVar kart_draft_range_max;
extern ConVar kart_draft_angle;
extern ConVar kart_draft_min_speed;
extern ConVar kart_draft_charge_time;
extern ConVar kart_draft_linger;
extern ConVar kart_spinout_time;
extern ConVar kart_spinout_turns;
extern ConVar kart_spinout_speed_scale;
extern ConVar kart_spinout_decel;
extern ConVar kart_stun_time;
extern ConVar kart_stun_speed_scale;
extern ConVar kart_hit_immunity;
extern ConVar kart_offroad_speed_scale;
extern ConVar kart_offroad_accel_scale;
extern ConVar kart_offroad_grip_scale;

// Off-road ground: slower, with less grip, unless the kart is boosting.
// The surface property (an index, see physprops) of the ground under a kart
// whose origin is vecOrigin: what is below its centre, so a kart is off-road
// when more than half of it is. -1 when there is none within
// KART_SURFACE_TRACE_DEPTH. The same on both sides for the same origin.
int KartGroundSurface( const Vector &vecOrigin, CBaseEntity *pKart );
// Its $surfaceprop name, "none" for -1.
const char *KartSurfaceName( int nSurfaceProp );
// Whether that name is one of the off-road ones (docs/mapping-guide.md).
bool KartIsOffroadSurface( int nSurfaceProp );

// Deep enough for the ground under the centre of the hull on the steepest bank a
// kart drives on (78 units for a corner) plus a hop (21 units at the default tuning).
#define KART_SURFACE_TRACE_DEPTH	100.0f

// forwardmove and sidemove of a full input: a held key (cl_forwardspeed and
// cl_sidespeed), a stick or trigger all the way, a bot.
#define KART_FULL_MOVE		450.0f

// A usercmd move as an input from -1 to 1, with kart_input_deadzone and a
// response curve (1 is linear). The same on the server and in prediction.
float KartInputAxis( float flMove, float flCurve );

inline float KartThrottleInput( float flForwardMove )	{ return KartInputAxis( flForwardMove, 1.0f ); }
inline float KartSteerInput( float flSideMove )			{ return KartInputAxis( flSideMove, kart_steer_curve.GetFloat() ); }

// m_nKartSteer, the steering other players see drawn: -KART_NET_STEER_MAX (full
// left) to KART_NET_STEER_MAX.
#define KART_NET_STEER_MAX	15
#define KART_NET_STEER_BITS	5	// signed

// For a drift blend (m_flKartDriftBlend: +1 fully in a right drift, -1 a left one,
// 0 none): the drift's weight in the turn rate (0 to 1) and its share of the slip
// angle in degrees. The rest of the slip is the velocity lagging in a turn.
float KartDriftWeight( float flBlend );
float KartDriftSlip( float flBlend );

// Seconds the drift blend takes from 0 to 1.
float KartDriftBlendTime( void );

// What an item does to the kart it hits (CHL2MP_Player::KartApplyHit). The
// kart movement plays the state out until m_flKartHitEndTime.
enum KartHitType
{
	KART_HIT_NONE = 0,
	KART_HIT_SPINOUT,	// spins kart_spinout_turns times and skids to a stop, no inputs
	KART_HIT_STUN,		// shorter: no spin, no hop or drift, speed capped

	KART_HIT_COUNT
};

#define KART_NET_HIT_BITS	2	// m_nKartHitState, 0 to KART_HIT_COUNT - 1

#define KART_EVENT_HIT			"kart_hit"			// userid, attacker, type
#define KART_SOUND_HIT_SPINOUT	"Kart.HitSpinout"	// a spin-out, on top of the impact
#define KART_SOUND_HIT_IMPACT	"Kart.HitImpact"	// any hit

// Buffer item: a shield that takes the next hit in place of the kart.
#define KART_SOUND_BUFFER_UP	"Kart.BufferUp"		// the shield goes up
#define KART_SOUND_BUFFER_POP	"Kart.BufferPop"	// it takes a hit and breaks

// Boost pads a map can have (kart_boost_pad.h): one bit each in
// CHL2MP_Player::m_nKartPadsTouched.
#define KART_MAX_BOOST_PADS	32

// Below this speed (units per second, either way) the kart counts as stopped:
// holding the brake there starts the reverse delay.
#define KART_STOPPED_SPEED	1.0f

// Fastest sideways slide a bump from another kart can give, in units per second.
#define KART_MAX_SIDE_SPEED	300.0f

// Kart collision hull and eye position. A kart does not crouch, so the duck
// hull is the standing hull and the duck view is the standing view.
// The hull is an axis-aligned box that doesn't turn with the kart, so it can't
// match the 123 x 71 x 43 kart model: it is about as wide as the model and tall
// enough for the wing (and the scrap kart's roll hoop). The kart movement covers
// the nose and tail with the body below. The view is at the model's vehicle_driver_eyes.
#define KART_HULL_MIN	Vector( -32, -32, 0 )
#define KART_HULL_MAX	Vector( 32, 32, 48 )
#define KART_VIEW		Vector( 0, 0, 40 )
#define KART_DEAD_VIEW	Vector( 0, 0, 14 )

// The kart's body, which does turn with it: how far the kart model reaches from
// the origin to the nose, to the tail and to each side. The kart
// movement keeps it out of walls (CKartGameMovement::KartCollideBody).
#define KART_BODY_NOSE			60.0f
#define KART_BODY_TAIL			63.0f
#define KART_BODY_HALF_WIDTH	35.0f

// The racer kart, built for this mod (assets_src/kart_racer/). Its attachments,
// which every kart model built for the mod has: wheel_fl/fr/rl/rr (tyre contact
// patches), exhaust, vehicle_driver_eyes and item_hold (behind the kart).
#define KART_DEFAULT_MODEL		"models/kart/kart_racer.mdl"

// The kart driver's seated animations (assets_src/kart_driver/), played on the
// driver's own player model by bone name. Precached by the server.
#define KART_DRIVER_ANIMS		"models/kart/driver_anims.mdl"

// The scrap kart (assets_src/kart_scrap/), the default before the racer kart.
// Still precached for kart_model.
#define KART_SCRAP_MODEL		"models/kart/kart_scrap.mdl"

// The earlier placeholder, HL2's jeep: Valve content, mounted from
// hl2_misc.vpk and referenced by path only. Still precached for kart_model.
// Its nose points along the model's -Y, so it renders turned by this much.
#define KART_PLACEHOLDER_MODEL	"models/buggy.mdl"
#define KART_PLACEHOLDER_YAW	90.0f

// The karts a player can pick: cl_kart_model (client userinfo) holds a name from
// this list. The server precaches them all and bots pick from them too. A new
// kart needs nothing else than a line in kart_shareddefs.cpp.
struct KartBody_t
{
	const char	*pszName;			// for cl_kart_model
	const char	*pszDisplayName;	// in the selection panel
	const char	*pszModel;
};
#define KART_BODY_COUNT		2
extern const KartBody_t g_KartBodies[KART_BODY_COUNT];

// Index into g_KartBodies, or -1.
int KartBody_FindByName( const char *pszName );
int KartBody_FindByModel( const char *pszModel );

// Range of m_flKartSpeed as sent to other players (12 bits over this range
// gives 0.5 u/s steps). The local player gets the unscaled float.
#define KART_NET_SPEED_MIN	-1024.0f
#define KART_NET_SPEED_MAX	1024.0f

// HUD elements that mean nothing in a kart: no suit, no health, no weapons.
#define KART_HIDEHUD_BITS	( HIDEHUD_HEALTH | HIDEHUD_WEAPONSELECTION | HIDEHUD_CROSSHAIR | HIDEHUD_FLASHLIGHT )

// Kart color palette: cl_kart_color (client userinfo) indexes into it. Tint only,
// until custom models with $colortint arrive.
#define KART_COLOR_COUNT	8
#define KART_NET_COLOR_BITS	3
extern const color32 g_KartColors[KART_COLOR_COUNT];

#endif // KART_SHAREDDEFS_H
