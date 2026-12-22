//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Shared kart-mode definitions. See kart_shareddefs.h.
//
//=============================================================================//

#include "cbase.h"
#include "kart_shareddefs.h"
#include "util_shared.h"
#include "vphysics_interface.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar kart_enabled( "kart_enabled", "1", FCVAR_REPLICATED | FCVAR_NOTIFY, "Players spawn as karts instead of HL2DM characters. Takes effect on respawn." );
ConVar kart_model( "kart_model", KART_DEFAULT_MODEL, FCVAR_REPLICATED | FCVAR_NOTIFY, "Kart model of players who picked no kart (cl_kart_model), e.g. " KART_SCRAP_MODEL " or " KART_PLACEHOLDER_MODEL ". Takes effect on respawn. A model not precached at map start (set it before the map loads) falls back to " KART_DEFAULT_MODEL "." );

// Race flow. Replicated so the HUD can show "WAITING FOR PLAYERS (n/m)".
ConVar kart_min_players( "kart_min_players", "1", FCVAR_REPLICATED | FCVAR_NOTIFY, "Karts needed before a race starts (unless every kart says mp_ready_signal in chat).", true, 1, true, MAX_PLAYERS );

// Movement tuning (defaults duplicated in cfg/kart_tuning.cfg, which server.cfg and listenserver.cfg exec at map start).
#define KART_TUNING_FLAGS	( FCVAR_REPLICATED | FCVAR_NOTIFY )

// Speed
ConVar kart_max_speed( "kart_max_speed", "650", KART_TUNING_FLAGS, "Kart top speed with the throttle held, in units per second." );
ConVar kart_accel( "kart_accel", "300", KART_TUNING_FLAGS, "Kart acceleration toward top speed above kart_accel_low_threshold, in units per second squared." );
ConVar kart_accel_low( "kart_accel_low", "500", KART_TUNING_FLAGS, "Kart acceleration below kart_accel_low_threshold (launch from a standstill), in units per second squared." );
ConVar kart_accel_low_threshold( "kart_accel_low_threshold", "300", KART_TUNING_FLAGS, "Below this speed (units per second) the kart accelerates at kart_accel_low." );
ConVar kart_brake_decel( "kart_brake_decel", "500", KART_TUNING_FLAGS, "Kart deceleration with the opposite throttle held, in units per second squared." );
ConVar kart_reverse_speed( "kart_reverse_speed", "150", KART_TUNING_FLAGS, "Kart top speed in reverse, in units per second." );
ConVar kart_reverse_accel( "kart_reverse_accel", "250", KART_TUNING_FLAGS, "Kart acceleration in reverse, in units per second squared." );
ConVar kart_reverse_delay( "kart_reverse_delay", "0.25", KART_TUNING_FLAGS, "Seconds the kart waits at a standstill with the brake held before it reverses." );
ConVar kart_coast_decel( "kart_coast_decel", "120", KART_TUNING_FLAGS, "Kart deceleration with no throttle, in units per second squared." );

// Steering
ConVar kart_turn_rate_low( "kart_turn_rate_low", "120", KART_TUNING_FLAGS, "Kart steering rate at low speed, in degrees per second." );
ConVar kart_turn_rate_high( "kart_turn_rate_high", "70", KART_TUNING_FLAGS, "Kart steering rate at kart_max_speed, in degrees per second." );
ConVar kart_turn_min_speed( "kart_turn_min_speed", "20", KART_TUNING_FLAGS, "Below this speed (units per second) the kart cannot turn." );
ConVar kart_steer_ramp( "kart_steer_ramp", "0.12", KART_TUNING_FLAGS, "Seconds the steering takes to go from straight to full while a steer key is held (0 = at once).", true, 0.0f, false, 0.0f );
ConVar kart_steer_return( "kart_steer_return", "0.08", KART_TUNING_FLAGS, "Seconds the steering takes to go from full back to straight with no steer key held (0 = at once). Steering the other way unwinds it at this rate and kart_steer_ramp's together.", true, 0.0f, false, 0.0f );
ConVar kart_grip( "kart_grip", "14", KART_TUNING_FLAGS, "How fast the kart's direction of travel turns toward its heading at a standstill, in fractions per second. Lower slides more.", true, 1.0f, false, 0.0f );
ConVar kart_grip_high_speed( "kart_grip_high_speed", "9", KART_TUNING_FLAGS, "kart_grip at kart_max_speed; in between it follows the speed.", true, 1.0f, false, 0.0f );
ConVar kart_turn_scrub( "kart_turn_scrub", "0.08", KART_TUNING_FLAGS, "Fraction of the top speed the kart loses while steering fully (not in a drift, a boost or the air).", true, 0.0f, true, 1.0f );

// Analog input (gamepad sticks and triggers; a held key is always a full input)
ConVar kart_input_deadzone( "kart_input_deadzone", "0.1", KART_TUNING_FLAGS, "Fraction of a stick's or trigger's travel that does nothing. The rest is stretched over the full range.", true, 0, true, 0.9 );
ConVar kart_steer_curve( "kart_steer_curve", "1.5", KART_TUNING_FLAGS, "Response curve of analog steering: the stick's travel to this power. 1 is linear, higher is finer near the centre.", true, 0.25, true, 4 );

// Air
ConVar kart_air_turn_scale( "kart_air_turn_scale", "0.5", KART_TUNING_FLAGS, "Steering rate multiplier while the kart is airborne." );
ConVar kart_air_control( "kart_air_control", "2", KART_TUNING_FLAGS, "How fast the airborne kart's velocity turns toward its heading, in fractions per second (0 = none)." );

// Slopes
ConVar kart_slope_gravity( "kart_slope_gravity", "0.5", KART_TUNING_FLAGS, "How much of gravity along a slope pulls on the kart: slows it uphill, speeds it up downhill (0 = none, 1 = all of it)." );
ConVar kart_slope_top_speed( "kart_slope_top_speed", "0.4", KART_TUNING_FLAGS, "How much a slope changes top speed: by this times the sine of the slope, so at 0.4 a 30 degree hill is 20% slower up and faster down." );
ConVar kart_crest_speed( "kart_crest_speed", "700", KART_TUNING_FLAGS, "Up to this speed (units per second) the kart follows the road over a crest; faster it takes off. A ramp that ends in a drop throws it at any speed." );
ConVar kart_bank_normal( "kart_bank_normal", "0.5", KART_TUNING_FLAGS, "Steepest bank the kart can drive along, as its normal's z (0.5 = 60 degrees). Ground down to 0.7 (45 degrees) can always be driven on." );
ConVar kart_bank_min_speed( "kart_bank_min_speed", "200", KART_TUNING_FLAGS, "Below this speed (units per second) the kart slides off a bank steeper than 45 degrees." );

// Wall bumps
ConVar kart_bump_threshold( "kart_bump_threshold", "100", KART_TUNING_FLAGS, "Speed (units per second) a collision has to take off the kart for a bump." );
ConVar kart_bump_restitution( "kart_bump_restitution", "0.5", KART_TUNING_FLAGS, "Fraction of the speed left along the heading that the kart keeps after a bump." );
ConVar kart_bump_cooldown( "kart_bump_cooldown", "0.3", KART_TUNING_FLAGS, "Minimum seconds between two kart bump sounds." );

// Kart to kart bumps (server/hl2mp/kart_contact.cpp; the movement plays the sideways push out)
ConVar kart_bump_kart_push( "kart_bump_kart_push", "100", KART_TUNING_FLAGS, "Speed (units per second) two touching karts part at, on top of the bounce, however gently they met.", true, 0.0f, false, 0.0f );
ConVar kart_bump_kart_restitution( "kart_bump_kart_restitution", "0.4", KART_TUNING_FLAGS, "Fraction of the speed two karts met at that they bounce apart with.", true, 0.0f, true, 1.0f );
ConVar kart_bump_kart_decay( "kart_bump_kart_decay", "400", KART_TUNING_FLAGS, "How fast the tires stop the sideways slide another kart's bump gave, in units per second squared.", true, 0.0f, false, 0.0f );

// Hop and drift
ConVar kart_hop_velocity( "kart_hop_velocity", "160", KART_TUNING_FLAGS, "Upward speed of the kart's hop (jump tapped on the ground), in units per second." );
ConVar kart_drift_min_speed( "kart_drift_min_speed", "250", KART_TUNING_FLAGS, "Below this forward speed (units per second) the kart cannot drift, and a drift ends." );
ConVar kart_drift_min_steer( "kart_drift_min_steer", "0.2", KART_TUNING_FLAGS, "Steering (0 to 1, after kart_steer_curve) it takes to start a drift, so a stick just off centre does not pick a side.", true, 0, true, 1 );
ConVar kart_drift_slip_angle( "kart_drift_slip_angle", "25", KART_TUNING_FLAGS, "Degrees the kart's nose points into the turn past its direction of travel while drifting." );
ConVar kart_drift_turn_min( "kart_drift_turn_min", "45", KART_TUNING_FLAGS, "Drift turn rate while steering against the drift (widest line), in degrees per second." );
ConVar kart_drift_turn_max( "kart_drift_turn_max", "105", KART_TUNING_FLAGS, "Drift turn rate while steering into the drift (tightest line), in degrees per second." );
ConVar kart_drift_slip_rate( "kart_drift_slip_rate", "90", KART_TUNING_FLAGS, "How fast, at most, the slip angle builds up in a drift and straightens out after it, in degrees per second. The turn rate eases in and out with it." );

// Mini-turbo and boost
ConVar kart_turbo_charge_min( "kart_turbo_charge_min", "0.75", KART_TUNING_FLAGS, "Mini-turbo charge per second of drifting while steering against the drift." );
ConVar kart_turbo_charge_max( "kart_turbo_charge_max", "1.25", KART_TUNING_FLAGS, "Mini-turbo charge per second of drifting while steering into the drift (halfway between with no steer)." );
ConVar kart_turbo_tier1_time( "kart_turbo_tier1_time", "0.6", KART_TUNING_FLAGS, "Drift charge for a tier 1 mini-turbo." );
ConVar kart_turbo_tier2_time( "kart_turbo_tier2_time", "1.4", KART_TUNING_FLAGS, "Drift charge for a tier 2 mini-turbo." );
ConVar kart_turbo_tier3_time( "kart_turbo_tier3_time", "2.4", KART_TUNING_FLAGS, "Drift charge for a tier 3 mini-turbo." );
ConVar kart_turbo_tier1_duration( "kart_turbo_tier1_duration", "0.6", KART_TUNING_FLAGS, "Seconds of boost from releasing a drift at tier 1." );
ConVar kart_turbo_tier2_duration( "kart_turbo_tier2_duration", "1.0", KART_TUNING_FLAGS, "Seconds of boost from releasing a drift at tier 2." );
ConVar kart_turbo_tier3_duration( "kart_turbo_tier3_duration", "1.6", KART_TUNING_FLAGS, "Seconds of boost from releasing a drift at tier 3." );
ConVar kart_boost_scale( "kart_boost_scale", "1.3", KART_TUNING_FLAGS, "Speed of a drift mini-turbo boost, as a multiple of kart_max_speed." );
ConVar kart_boost_decay( "kart_boost_decay", "400", KART_TUNING_FLAGS, "How fast a kart above kart_max_speed (after a boost) slows back down to it, in units per second squared." );

// Slipstream
ConVar kart_draft_bonus( "kart_draft_bonus", "0.08", KART_TUNING_FLAGS, "Top speed a kart gains from another kart's slipstream, as a fraction of kart_max_speed (0 turns slipstreams off).", true, 0.0f, true, 1.0f );
ConVar kart_draft_range_min( "kart_draft_range_min", "100", KART_TUNING_FLAGS, "A kart closer than this behind another one is not in its slipstream, in units." );
ConVar kart_draft_range_max( "kart_draft_range_max", "500", KART_TUNING_FLAGS, "How far behind a kart its slipstream reaches, in units (0 turns slipstreams off)." );
ConVar kart_draft_angle( "kart_draft_angle", "15", KART_TUNING_FLAGS, "Degrees off straight behind a kart, to either side, that its slipstream covers (0 turns slipstreams off)." );
ConVar kart_draft_min_speed( "kart_draft_min_speed", "0.6", KART_TUNING_FLAGS, "Both karts must be faster than this fraction of kart_max_speed for a slipstream." );
ConVar kart_draft_charge_time( "kart_draft_charge_time", "1.5", KART_TUNING_FLAGS, "Seconds in a slipstream before the speed bonus starts (0 = at once)." );
ConVar kart_draft_linger( "kart_draft_linger", "1.0", KART_TUNING_FLAGS, "Seconds the slipstream bonus lasts after leaving the slipstream." );

// Hit reactions
ConVar kart_spinout_time( "kart_spinout_time", "1.0", KART_TUNING_FLAGS, "Seconds a kart spins out for when an item hits it, with no inputs." );
ConVar kart_spinout_turns( "kart_spinout_turns", "2", KART_TUNING_FLAGS, "Full turns the kart's body spins through during a spin-out (drawn only: the heading does not change)." );
ConVar kart_spinout_speed_scale( "kart_spinout_speed_scale", "0.5", KART_TUNING_FLAGS, "Fraction of its speed a kart keeps when it starts to spin out." );
ConVar kart_spinout_decel( "kart_spinout_decel", "500", KART_TUNING_FLAGS, "How fast a spinning-out kart skids to a stop, in units per second squared." );
ConVar kart_stun_time( "kart_stun_time", "0.5", KART_TUNING_FLAGS, "Seconds a kart is stunned for: it steers and drives, but cannot hop or drift and is held to kart_stun_speed_scale." );
ConVar kart_stun_speed_scale( "kart_stun_speed_scale", "0.5", KART_TUNING_FLAGS, "A stunned kart's speed is cut to this fraction when hit and held under this fraction of kart_max_speed until the stun ends." );
ConVar kart_hit_immunity( "kart_hit_immunity", "1.0", KART_TUNING_FLAGS, "Seconds after a spin-out or stun ends during which the kart cannot be hit again." );

//-----------------------------------------------------------------------------
// Purpose: A usercmd move (forwardmove or sidemove) as an input from -1 to 1:
//			KART_FULL_MOVE or more is full, the dead zone is cut out and the rest
//			raised to flCurve. A full move is exactly 1 whatever the tuning, so
//			keys and bots don't depend on it.
//-----------------------------------------------------------------------------
float KartInputAxis( float flMove, float flCurve )
{
	if ( !IsFinite( flMove ) )		// straight from the client
		return 0.0f;

	const float flDeadzone = clamp( kart_input_deadzone.GetFloat(), 0.0f, 0.9f );
	const float flTravel = MIN( fabs( flMove ) / KART_FULL_MOVE, 1.0f );
	if ( flTravel <= flDeadzone )
		return 0.0f;

	const float flInput = powf( ( flTravel - flDeadzone ) / ( 1.0f - flDeadzone ), flCurve );
	return ( flMove < 0.0f ) ? -flInput : flInput;
}

// Off-road
ConVar kart_offroad_speed_scale( "kart_offroad_speed_scale", "0.6", KART_TUNING_FLAGS, "Kart top speed on grass, dirt, sand, gravel and mud, as a fraction of its normal top speed. A boost ignores it. 1: no penalty.", true, 0.1f, true, 1.0f );
ConVar kart_offroad_accel_scale( "kart_offroad_accel_scale", "0.6", KART_TUNING_FLAGS, "Kart acceleration off-road, as a fraction of its normal acceleration. A boost ignores it.", true, 0.1f, true, 1.0f );
ConVar kart_offroad_grip_scale( "kart_offroad_grip_scale", "0.85", KART_TUNING_FLAGS, "Kart steering and drift turn rates off-road, as a fraction of the normal rates: less grip, wider turns. A boost ignores it.", true, 0.1f, true, 1.0f );

// Off-road surfaces, by $surfaceprop name. The game material letter won't do:
// gravel shares concrete's, and rubber, carpet and cardboard share dirt's.
// Keep the list in docs/mapping-guide.md the same.
static const char *s_pszKartOffroadSurfaces[] =
{
	"grass",
	"dirt",
	"mud",
	"sand",
	"antlionsand",
	"gravel",
};

int KartGroundSurface( const Vector &vecOrigin, CBaseEntity *pKart )
{
	// A line, not the hull: a hull across the edge of the road touches both
	// surfaces and reports either. Other karts don't count as ground.
	trace_t tr;
	UTIL_TraceLine( vecOrigin + Vector( 0.0f, 0.0f, 8.0f ), vecOrigin - Vector( 0.0f, 0.0f, KART_SURFACE_TRACE_DEPTH ),
		MASK_PLAYERSOLID_BRUSHONLY, pKart, COLLISION_GROUP_PLAYER_MOVEMENT, &tr );

	if ( tr.fraction == 1.0f || tr.startsolid )
		return -1;

	return tr.surface.surfaceProps;
}

const char *KartSurfaceName( int nSurfaceProp )
{
	const char *pszName = ( nSurfaceProp >= 0 ) ? physprops->GetPropName( nSurfaceProp ) : NULL;
	return pszName ? pszName : "none";
}

bool KartIsOffroadSurface( int nSurfaceProp )
{
	const char *pszName = KartSurfaceName( nSurfaceProp );
	for ( int i = 0; i < ARRAYSIZE( s_pszKartOffroadSurfaces ); i++ )
	{
		if ( !Q_stricmp( pszName, s_pszKartOffroadSurfaces[i] ) )
			return true;
	}
	return false;
}

const KartBody_t g_KartBodies[KART_BODY_COUNT] =
{
	{ "racer",	"Racer",	KART_DEFAULT_MODEL },
	{ "scrap",	"Scrap",	KART_SCRAP_MODEL },
};

int KartBody_FindByName( const char *pszName )
{
	for ( int i = 0; pszName && i < KART_BODY_COUNT; i++ )
	{
		if ( !Q_stricmp( pszName, g_KartBodies[i].pszName ) )
			return i;
	}
	return -1;
}

int KartBody_FindByModel( const char *pszModel )
{
	for ( int i = 0; pszModel && i < KART_BODY_COUNT; i++ )
	{
		if ( !Q_stricmp( pszModel, g_KartBodies[i].pszModel ) )
			return i;
	}
	return -1;
}

const color32 g_KartColors[KART_COLOR_COUNT] =
{
	{ 230,  60,  60, 255 },	// red
	{  60, 120, 230, 255 },	// blue
	{  70, 200,  90, 255 },	// green
	{ 245, 210,  50, 255 },	// yellow
	{ 240, 140,  40, 255 },	// orange
	{ 170,  80, 220, 255 },	// purple
	{  60, 210, 210, 255 },	// cyan
	{ 240, 120, 190, 255 },	// pink
};

//-----------------------------------------------------------------------------
// Purpose: The weight (0 to 1) of the drift in the turn rate and the slip angle
//			for a drift blend (m_flKartDriftBlend, signed): eased at both ends, so
//			neither jumps as a drift starts or ends.
//-----------------------------------------------------------------------------
float KartDriftWeight( float flBlend )
{
	return SimpleSpline( MIN( fabs( flBlend ), 1.0f ) );
}

//-----------------------------------------------------------------------------
// Purpose: The drift's share of the slip angle for a drift blend. Positive yaw is
//			left and a positive blend is a right drift, which turns the heading to
//			the right of the velocity: a negative angle.
//-----------------------------------------------------------------------------
float KartDriftSlip( float flBlend )
{
	float flSlip = KartDriftWeight( flBlend ) * kart_drift_slip_angle.GetFloat();
	return ( flBlend > 0.0f ) ? -flSlip : flSlip;
}

//-----------------------------------------------------------------------------
// Purpose: Seconds a drift takes to ease in or out: as long as the slip angle needs
//			when it moves at kart_drift_slip_rate at its fastest, halfway. 1.5 is the
//			steepest slope of the ease curve (KartDriftWeight).
//-----------------------------------------------------------------------------
float KartDriftBlendTime( void )
{
	return 1.5f * kart_drift_slip_angle.GetFloat() / MAX( kart_drift_slip_rate.GetFloat(), 1.0f );
}
