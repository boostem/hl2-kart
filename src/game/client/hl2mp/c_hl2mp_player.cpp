//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose:		Player for HL2.
//
//=============================================================================//

#include "cbase.h"
#include "vcollide_parse.h"
#include "c_hl2mp_player.h"
#include "kart_items.h"
#include "view.h"
#include "ivieweffects.h"
#include "prediction.h"
#include "takedamageinfo.h"
#include "hl2mp_gamerules.h"
#include "kart_shareddefs.h"
#include "igamesystem.h"
#include "kart_items.h"
#include "in_buttons.h"
#include "input.h"
#include "model_types.h"
#include "iviewrender_beams.h"			// flashlight beam
#include "r_efx.h"
#include "dlight.h"
#include "soundenvelope.h"
#include "bone_setup.h"
#include "datacache/imdlcache.h"
#include "animation.h"
#include "clienteffectprecachesystem.h"
#include "inputsystem/iinputsystem.h"
#include <vgui/ISurface.h>
#include <vgui_controls/Controls.h>

// Don't alias here
#if defined( CHL2MP_Player )
#undef CHL2MP_Player	
#endif

// misyl: Can be set to Msg if you want some info for debugging prediction
#define MsgPredTest(...)
#define MsgPredTest2(...)

ConVar sv_infinite_aux_power( "sv_infinite_aux_power", "0", FCVAR_CHEAT | FCVAR_REPLICATED );

ConVar kart_gamepad_triggers( "kart_gamepad_triggers", "0", FCVAR_ARCHIVE, "1: a gamepad's right trigger is the throttle and its left one the brake, both analog (cfg/kart_gamepad.cfg sets it). 0: the triggers do what they are bound to." );

ConVar kart_engine_pitch_min( "kart_engine_pitch_min", "85", FCVAR_ARCHIVE, "Kart engine loop pitch at a standstill (percent)." );
ConVar kart_engine_pitch_max( "kart_engine_pitch_max", "170", FCVAR_ARCHIVE, "Kart engine loop pitch at kart_max_speed (percent)." );

ConVar kart_skidmarks( "kart_skidmarks", "1", FCVAR_ARCHIVE, "Leave tire marks behind drifting karts." );
ConVar kart_skidmark_interval( "kart_skidmark_interval", "24", FCVAR_ARCHIVE, "Units a drifting kart travels between tire marks." );

extern ConVar r_decals;

// Chase camera. Client only: the camera never feeds back into movement.
ConVar kart_cam_dist( "kart_cam_dist", "220", FCVAR_ARCHIVE, "Kart chase camera distance behind the kart." );
ConVar kart_cam_height( "kart_cam_height", "70", FCVAR_ARCHIVE, "Kart chase camera height above the look-at point." );
ConVar kart_cam_target_height( "kart_cam_target_height", "30", FCVAR_ARCHIVE, "Height of the chase camera's look-at point above the kart origin." );
ConVar kart_cam_follow( "kart_cam_follow", "6", FCVAR_ARCHIVE, "How quickly the chase camera swings in behind the kart in turns: it trails a steady turn by 1/this seconds. Higher is stiffer.", true, 0.5f, true, 100.0f );
ConVar kart_cam_pos_follow( "kart_cam_pos_follow", "5", FCVAR_ARCHIVE, "How quickly the chase camera absorbs sudden speed changes (wall bumps, boosts). Higher is stiffer.", true, 0.5f, true, 100.0f );
ConVar kart_cam_vert_follow( "kart_cam_vert_follow", "2", FCVAR_ARCHIVE, "How quickly the chase camera follows the kart up and down over hops and kerbs. Lower is smoother.", true, 0.5f, true, 100.0f );
ConVar kart_cam_vert_max( "kart_cam_vert_max", "40", FCVAR_ARCHIVE, "Most units the chase camera's height may trail the kart's.", true, 0.0f, false, 0.0f );
ConVar kart_cam_slope( "kart_cam_slope", "0.75", FCVAR_ARCHIVE, "How much of the slope under the kart the chase camera pitches with: 0 stays level, 1 is all of it.", true, 0.0f, true, 1.0f );
ConVar kart_cam_slope_follow( "kart_cam_slope_follow", "4", FCVAR_ARCHIVE, "How quickly the chase camera pitches to a new slope. Higher is stiffer.", true, 0.5f, true, 100.0f );
ConVar kart_cam_drift_angle( "kart_cam_drift_angle", "8", FCVAR_ARCHIVE, "Degrees the chase camera looks into the turn while drifting.", true, 0.0f, true, 45.0f );
ConVar kart_cam_drift_follow( "kart_cam_drift_follow", "4", FCVAR_ARCHIVE, "How quickly the drift look eases in and out. Higher is quicker.", true, 0.5f, true, 100.0f );
ConVar kart_cam_wall_ease( "kart_cam_wall_ease", "4", FCVAR_ARCHIVE, "How quickly the chase camera eases back out after a wall pulled it in. Higher is quicker.", true, 0.5f, true, 100.0f );
ConVar kart_cam_fov( "kart_cam_fov", "95", FCVAR_ARCHIVE, "Kart chase camera field of view." );
ConVar cl_kart_steer_angle( "cl_kart_steer_angle", "25", FCVAR_ARCHIVE, "Kart front wheel steering lock at low speed, in degrees. It shrinks with the turn rate at speed." );
ConVar cl_kart_steer_ratio( "cl_kart_steer_ratio", "3", FCVAR_ARCHIVE, "Kart steering ratio: degrees the steering wheel turns per degree of the front wheels." );
ConVar cl_kart_steer_speed( "cl_kart_steer_speed", "10", FCVAR_ARCHIVE, "How quickly the kart's drawn steering follows the input. Higher is snappier." );
ConVar cl_kart_driver( "cl_kart_driver", "1", FCVAR_ARCHIVE, "Draw a driver in karts that have grip_l/grip_r attachments." );
ConVar cl_kart_driver_seat( "cl_kart_driver_seat", "-7 0 25", FCVAR_ARCHIVE, "Where the driver's pelvis sits, in kart model space (x forward, y left, z up)." );
ConVar cl_kart_driver_feet( "cl_kart_driver_feet", "24 6 12", FCVAR_ARCHIVE, "Where the driver's feet rest, in kart model space; y is mirrored for the right foot." );
ConVar cl_kart_driver_tilt( "cl_kart_driver_tilt", "5", FCVAR_ARCHIVE, "Degrees the driver's upper body leans forward towards the steering wheel, when it is posed in code (without " KART_DRIVER_ANIMS ")." );
ConVar cl_kart_driver_lean( "cl_kart_driver_lean", "12", FCVAR_ARCHIVE, "Degrees the driver's upper body leans into a full turn." );
ConVar cl_kart_driver_look( "cl_kart_driver_look", "30", FCVAR_ARCHIVE, "Degrees the driver's head turns to look into a turn." );
ConVar cl_kart_steer_drift_counter( "cl_kart_steer_drift_counter", "0.15 0.5 0.9", FCVAR_ARCHIVE, "Counter-steer in a drift as a fraction of cl_kart_steer_angle: steering into the drift, no steer, steering against it." );
ConVar kart_cam_min_dist( "kart_cam_min_dist", "80", FCVAR_ARCHIVE, "Hide the local kart when a wall pulls the chase camera closer than this to it." );
ConVar cl_kart_camera_effects( "cl_kart_camera_effects", "1", FCVAR_ARCHIVE, "Speed effects of the kart chase camera: wider view with speed and on a boost, pull-back, shakes, landing dip and speed streaks. 0 turns all of them off.", true, 0.0f, true, 1.0f );
ConVar kart_cam_speed_fov( "kart_cam_speed_fov", "6", FCVAR_ARCHIVE, "Degrees the kart chase camera's field of view widens from a standstill to top speed.", true, 0.0f, true, 30.0f );
ConVar kart_cam_land_dip( "kart_cam_land_dip", "10", FCVAR_ARCHIVE, "Units the kart chase camera dips when the kart lands hard from a jump.", true, 0.0f, true, 40.0f );
ConVar kart_boost_shake( "kart_boost_shake", "1.5", FCVAR_ARCHIVE, "Strength of the short kart chase camera shake when a boost starts.", true, 0.0f, true, 10.0f );
ConVar kart_boost_fov_kick( "kart_boost_fov_kick", "12", FCVAR_ARCHIVE, "Degrees the kart chase camera's field of view widens while boosting." );
ConVar kart_boost_cam_pullback( "kart_boost_cam_pullback", "30", FCVAR_ARCHIVE, "Units the kart chase camera pulls back while boosting." );
ConVar kart_boost_cam_blend( "kart_boost_cam_blend", "0.2", FCVAR_ARCHIVE, "Seconds the boost FOV kick and pull-back take to ease in and out." );
ConVar kart_boost_fx( "kart_boost_fx", "1", FCVAR_ARCHIVE, "Draw the boost exhaust flame and mini-turbo drift sparks on karts." );
ConVar kart_offroad_fx( "kart_offroad_fx", "1", FCVAR_ARCHIVE, "Draw dust from the rear wheels of karts driving off-road." );
ConVar kart_draft_fx( "kart_draft_fx", "1", FCVAR_ARCHIVE, "Draw faint wind streaks around your kart while it has the slipstream bonus." );
ConVar kart_tilt_smooth( "kart_tilt_smooth", "10", FCVAR_ARCHIVE, "How quickly a kart's model pitches and rolls to the ground under it. Higher is snappier, 0 draws karts level." );
ConVar kart_body_roll( "kart_body_roll", "4", FCVAR_ARCHIVE, "Degrees a kart's body rolls out of a full turn at speed. 0 is off.", true, 0.0f, true, 30.0f );
ConVar kart_body_drift_lean( "kart_body_drift_lean", "4", FCVAR_ARCHIVE, "Extra degrees a kart's body leans out of the turn while drifting. 0 is off.", true, 0.0f, true, 30.0f );
ConVar kart_body_pitch( "kart_body_pitch", "3", FCVAR_ARCHIVE, "Degrees a kart's body pitches back when launching and forward when braking hard. 0 is off.", true, 0.0f, true, 30.0f );
ConVar kart_body_squash( "kart_body_squash", "0.2", FCVAR_ARCHIVE, "Part of its height a kart's body is squashed by on a hard landing, before it rebounds. 0 is off.", true, 0.0f, true, 0.5f );
ConVar kart_wheel_spin( "kart_wheel_spin", "1", FCVAR_ARCHIVE, "How fast a kart's wheels are drawn rolling: 1 matches its speed, 0 is off.", true, 0.0f, true, 4.0f );

CLIENTEFFECT_REGISTER_BEGIN( PrecacheKartBoostFX )
CLIENTEFFECT_MATERIAL( "effects/kart_glow" )
CLIENTEFFECT_MATERIAL( "particle/particle_smokegrenade" )
CLIENTEFFECT_MATERIAL( "sprites/light_glow02_add" )
CLIENTEFFECT_MATERIAL( "sprites/flamelet1" )
CLIENTEFFECT_MATERIAL( "sprites/flamelet2" )
CLIENTEFFECT_MATERIAL( "sprites/flamelet3" )
CLIENTEFFECT_MATERIAL( "sprites/flamelet4" )
CLIENTEFFECT_MATERIAL( "sprites/flamelet5" )
CLIENTEFFECT_REGISTER_END()

LINK_ENTITY_TO_CLASS( player, C_HL2MP_Player );

// specific to the local player
BEGIN_RECV_TABLE_NOBASE( C_HL2MP_Player, DT_HL2MPLocalPlayerExclusive )
	RecvPropVectorXY( RECVINFO_NAME( m_vecNetworkOrigin, m_vecOrigin ) ),
	RecvPropFloat( RECVINFO_NAME( m_vecNetworkOrigin[2], m_vecOrigin[2] ) ),

	RecvPropFloat( RECVINFO( m_angEyeAngles[0] ) ),
	RecvPropFloat( RECVINFO( m_angEyeAngles[1] ) ),

	RecvPropFloat( RECVINFO( m_flKartSpeed ) ),
	RecvPropFloat( RECVINFO( m_flKartYaw ) ),
	RecvPropFloat( RECVINFO( m_flKartSideSpeed ) ),
	RecvPropFloat( RECVINFO( m_flKartReverseTime ) ),
	RecvPropFloat( RECVINFO( m_flKartBumpCooldown ) ),
	RecvPropFloat( RECVINFO( m_flKartSteerRamp ) ),
	RecvPropFloat( RECVINFO( m_flKartDriftBlend ) ),
	RecvPropFloat( RECVINFO( m_flKartSlipAngle ) ),
	RecvPropFloat( RECVINFO( m_flKartDriftTime ) ),
	RecvPropFloat( RECVINFO( m_flKartHopTime ) ),
	RecvPropFloat( RECVINFO( m_flKartDriftCharge ) ),
	RecvPropFloat( RECVINFO( m_flKartBoostScale ) ),
	RecvPropInt( RECVINFO( m_nKartPadsTouched ) ),
	RecvPropArray3( RECVINFO_ARRAY( m_flKartPadNextBoost ), RecvPropFloat( RECVINFO( m_flKartPadNextBoost[0] ) ) ),
	RecvPropBool( RECVINFO( m_bKartInDraft ) ),
	RecvPropFloat( RECVINFO( m_flKartDraftCharge ) ),
	RecvPropFloat( RECVINFO( m_flKartDraftEndTime ) ),
	RecvPropVector( RECVINFO( m_vecKartGroundNormal ) ),
END_RECV_TABLE()

// all players except the local player
BEGIN_RECV_TABLE_NOBASE( C_HL2MP_Player, DT_HL2MPNonLocalPlayerExclusive )
	RecvPropVectorXY( RECVINFO_NAME( m_vecNetworkOrigin, m_vecOrigin ) ),
	RecvPropFloat( RECVINFO_NAME( m_vecNetworkOrigin[2], m_vecOrigin[2] ) ),

	RecvPropFloat( RECVINFO( m_angEyeAngles[0] ) ),
	RecvPropFloat( RECVINFO( m_angEyeAngles[1] ) ),

	RecvPropFloat( RECVINFO( m_flKartSpeed ) ),
	RecvPropFloat( RECVINFO( m_flKartYaw ) ),
	RecvPropVector( RECVINFO( m_vecKartGroundNormal ) ),
END_RECV_TABLE()

IMPLEMENT_CLIENTCLASS_DT(C_HL2MP_Player, DT_HL2MP_Player, CHL2MP_Player)
	RecvPropDataTable( "hl2mplocaldata", 0, 0, &REFERENCE_RECV_TABLE( DT_HL2MPLocalPlayerExclusive ) ),
	RecvPropDataTable( "hl2mpnonlocaldata", 0, 0, &REFERENCE_RECV_TABLE( DT_HL2MPNonLocalPlayerExclusive ) ),

	RecvPropEHandle( RECVINFO( m_hRagdoll ) ),
	RecvPropInt( RECVINFO( m_iSpawnInterpCounter ) ),
	RecvPropInt( RECVINFO( m_iPlayerSoundType) ),
	RecvPropBool( RECVINFO( m_bKartMode ) ),
	RecvPropInt( RECVINFO( m_nKartDriftDir ) ),
	RecvPropInt( RECVINFO( m_nKartSteer ) ),
	RecvPropInt( RECVINFO( m_nKartDriverModel ) ),
	RecvPropInt( RECVINFO( m_nKartDriftTier ) ),
	RecvPropFloat( RECVINFO( m_flKartBoostEndTime ) ),
	RecvPropInt( RECVINFO( m_nKartHitState ) ),
	RecvPropFloat( RECVINFO( m_flKartHitEndTime ) ),
	RecvPropTime( RECVINFO( m_flKartBufferEndTime ) ),

	RecvPropInt( RECVINFO( m_nKartLap ) ),
	RecvPropInt( RECVINFO( m_nKartNextCheckpoint ) ),
	RecvPropFloat( RECVINFO( m_flKartProgress ) ),
	RecvPropInt( RECVINFO( m_nKartRacePosition ) ),
	RecvPropBool( RECVINFO( m_bKartFinished ) ),
	RecvPropTime( RECVINFO( m_flKartLapStartTime ) ),
	RecvPropFloat( RECVINFO( m_flKartBestLap ) ),
	RecvPropFloat( RECVINFO( m_flKartTotalTime ) ),
	RecvPropBool( RECVINFO( m_bKartLateJoin ) ),
	RecvPropBool( RECVINFO( m_bKartWrongWay ) ),

	RecvPropInt( RECVINFO( m_nKartItem ) ),
	RecvPropInt( RECVINFO( m_nKartItemCount ) ),
	RecvPropInt( RECVINFO( m_nKartRouletteItem ) ),
	RecvPropTime( RECVINFO( m_flKartRouletteEnd ) ),

	RecvPropBool( RECVINFO( m_fIsWalking ) ),
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_HL2MP_Player )
	DEFINE_PRED_FIELD( m_fIsWalking, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),

	DEFINE_PRED_FIELD( m_bKartMode, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_flKartSpeed, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.5f ),
	DEFINE_PRED_FIELD_TOL( m_flKartYaw, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.125f ),
	DEFINE_PRED_FIELD_TOL( m_flKartSideSpeed, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.5f ),
	DEFINE_PRED_FIELD_TOL( m_flKartReverseTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f ),
	DEFINE_PRED_FIELD_TOL( m_flKartBumpCooldown, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f ),
	DEFINE_PRED_FIELD( m_nKartDriftDir, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_nKartSteer, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_flKartSteerRamp, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f ),
	DEFINE_PRED_FIELD_TOL( m_flKartDriftBlend, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f ),
	DEFINE_PRED_FIELD_TOL( m_flKartSlipAngle, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.125f ),
	DEFINE_PRED_FIELD_TOL( m_flKartDriftTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f ),
	DEFINE_PRED_FIELD_TOL( m_flKartHopTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f ),
	DEFINE_PRED_FIELD_TOL( m_flKartDriftCharge, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f ),
	DEFINE_PRED_FIELD( m_nKartDriftTier, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_flKartBoostEndTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f ),
	DEFINE_PRED_FIELD_TOL( m_flKartBoostScale, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f ),
	DEFINE_PRED_FIELD( m_nKartPadsTouched, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_ARRAY_TOL( m_flKartPadNextBoost, FIELD_FLOAT, KART_MAX_BOOST_PADS, FTYPEDESC_INSENDTABLE, 0.001f ),
	// m_bKartInDraft is left out on purpose: prediction never changes it, it reads the server's latest.
	DEFINE_PRED_FIELD_TOL( m_flKartDraftCharge, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f ),
	DEFINE_PRED_FIELD_TOL( m_flKartDraftEndTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f ),
	DEFINE_PRED_FIELD_TOL( m_vecKartGroundNormal, FIELD_VECTOR, FTYPEDESC_INSENDTABLE, 0.01f ),
	DEFINE_PRED_FIELD( m_nKartHitState, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_flKartHitEndTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f ),

	// misyl: Ammo is server side entities in HL2MP. Not catastrophic to error about.
	// Just let the server stomp all over us.
	//
	// There is 1 instance in which is can be a runaway pred error, and that is if you have eg. ar2
	// with just altfire ammo, and get new ammo and we force reload. But the additional pred error sorts that out itself
	// without this for every pickup which is 1000% more common.
	DEFINE_PRED_ARRAY( m_iAmmo, FIELD_INTEGER, MAX_AMMO_TYPES, FTYPEDESC_INSENDTABLE | FTYPEDESC_OVERRIDE | FTYPEDESC_NOERRORCHECK ),
END_PREDICTION_DATA()

ConVar hl2_walkspeed( "hl2_walkspeed", "150", FCVAR_REPLICATED );
ConVar hl2_normspeed( "hl2_normspeed", "190", FCVAR_REPLICATED );
ConVar hl2_sprintspeed( "hl2_sprintspeed", "320", FCVAR_REPLICATED );

#define	HL2_WALK_SPEED hl2_walkspeed.GetFloat()
#define	HL2_NORM_SPEED hl2_normspeed.GetFloat()
#define	HL2_SPRINT_SPEED hl2_sprintspeed.GetFloat()

static ConVar cl_playermodel( "cl_playermodel", "none", FCVAR_USERINFO | FCVAR_ARCHIVE | FCVAR_SERVER_CAN_EXECUTE, "Default Player Model");
static ConVar cl_kart_color( "cl_kart_color", "0", FCVAR_USERINFO | FCVAR_ARCHIVE, "Kart color, 0-7" );

//-----------------------------------------------------------------------------
// Purpose: The server checks cl_kart_model again; this only tells whoever typed it.
//-----------------------------------------------------------------------------
static void KartModelChanged( IConVar *pConVar, const char *pszOldValue, float flOldValue )
{
	ConVarRef var( pConVar );
	if ( !var.GetString()[0] || KartBody_FindByName( var.GetString() ) >= 0 )
		return;

	Warning( "There is no kart \"%s\", so you get the server's default. The karts are:", var.GetString() );
	for ( int i = 0; i < KART_BODY_COUNT; i++ )
	{
		Warning( " %s", g_KartBodies[i].pszName );
	}
	Warning( "\n" );
}
static ConVar cl_kart_model( "cl_kart_model", "", FCVAR_USERINFO | FCVAR_ARCHIVE, "Your kart, by name (kart_select shows them), from the next race or respawn. Empty: the server's default.", KartModelChanged );
static ConVar cl_defaultweapon( "cl_defaultweapon", "weapon_physcannon", FCVAR_USERINFO | FCVAR_ARCHIVE, "Default Spawn Weapon");

void SpawnBlood (Vector vecSpot, const Vector &vecDir, int bloodColor, float flDamage);

//
// SUIT POWER DEVICES
//
#define SUITPOWER_CHARGE_RATE	12.5											// 100 units in 8 seconds

#ifdef HL2MP
	CSuitPowerDevice SuitDeviceSprint( bits_SUIT_DEVICE_SPRINT, 25.0f );				// 100 units in 4 seconds
#else
	CSuitPowerDevice SuitDeviceSprint( bits_SUIT_DEVICE_SPRINT, 12.5f );				// 100 units in 8 seconds
#endif

#ifdef HL2_EPISODIC
	CSuitPowerDevice SuitDeviceFlashlight( bits_SUIT_DEVICE_FLASHLIGHT, 1.111 );	// 100 units in 90 second
#else
	CSuitPowerDevice SuitDeviceFlashlight( bits_SUIT_DEVICE_FLASHLIGHT, 2.222 );	// 100 units in 45 second
#endif
CSuitPowerDevice SuitDeviceBreather( bits_SUIT_DEVICE_BREATHER, 6.7f );		// 100 units in 15 seconds (plus three padded seconds)

C_HL2MP_Player::C_HL2MP_Player() : m_PlayerAnimState( this ), m_iv_angEyeAngles( "C_HL2MP_Player::m_iv_angEyeAngles" )
{
	m_iIDEntIndex = 0;
	m_iSpawnInterpCounterCache = 0;

	m_angEyeAngles.Init();

	m_bKartMode = false;
	m_flKartSpeed = 0.0f;
	m_flKartYaw = 0.0f;
	m_flKartSideSpeed = 0.0f;
	m_flKartReverseTime = 0.0f;
	m_flKartBumpCooldown = 0.0f;
	m_nKartDriftDir = 0;
	m_nKartSteer = 0;
	m_flKartInputForward = 0.0f;
	m_flKartInputSide = 0.0f;
	m_flKartSteerRamp = 0.0f;
	m_flKartDriftBlend = 0.0f;
	m_flKartSlipAngle = 0.0f;
	m_flKartDriftTime = 0.0f;
	m_flKartHopTime = 0.0f;
	m_flKartDriftCharge = 0.0f;
	m_nKartDriftTier = 0;
	m_flKartBoostEndTime = 0.0f;
	m_flKartBoostScale = 1.0f;
	m_nKartPadsTouched = 0;
	for ( int i = 0; i < KART_MAX_BOOST_PADS; i++ )
	{
		m_flKartPadNextBoost.Set( i, 0.0f );
	}
	m_bKartInDraft = false;
	m_flKartDraftCharge = 0.0f;
	m_flKartDraftEndTime = 0.0f;
	m_vecKartGroundNormal.Init( 0.0f, 0.0f, 1.0f );
	m_vecKartTiltNormal.Init( 0.0f, 0.0f, 1.0f );
	m_flKartTiltTime = 0.0f;
	m_nKartHitState = KART_HIT_NONE;
	m_flKartHitEndTime = 0.0f;
	m_flKartBufferEndTime = 0.0f;
	m_angKartRenderAngles.Init();
	m_vecKartRenderOrigin.Init();
	m_vecKartRenderBase.Init();
	m_vecKartRenderTilt.Init( 0.0f, 0.0f, 1.0f );

	m_nKartLap = 0;
	m_nKartNextCheckpoint = 0;
	m_flKartProgress = 0.0f;
	m_nKartRacePosition = 0;
	m_bKartFinished = false;
	m_flKartLapStartTime = 0.0f;
	m_flKartBestLap = 0.0f;
	m_flKartTotalTime = 0.0f;
	m_bKartLateJoin = false;
	m_bKartWrongWay = false;

	m_nKartItem = 0;
	m_nKartItemCount = 0;
	m_nKartRouletteItem = 0;
	m_flKartRouletteEnd = 0.0f;

	m_pKartEngineIdle = NULL;
	m_pKartEngineRev = NULL;
	m_pKartSkid = NULL;
	m_flKartSoundLastSpeed = 0.0f;

	m_vecKartSkidLastPos.Init();
	m_flKartSkidDist = 0.0f;
	m_bKartSkidActive = false;

	m_flKartExhaustAccum = 0.0f;
	m_flKartSparkAccum = 0.0f;
	m_flKartDustAccum = 0.0f;
	m_flKartDraftAccum = 0.0f;

	m_flKartCamYaw = 0.0f;
	m_flKartCamYawVel = 0.0f;
	m_flKartCamLastYaw = 0.0f;
	m_vecKartCamPos.Init();
	m_vecKartCamVel.Init();
	m_vecKartCamLastTarget.Init();
	m_vecKartCamSlope.Init();
	m_vecKartCamSlopeVel.Init();
	m_vecKartCamSlopeTarget.Init();
	m_flKartCamAirTime = 0.0f;
	m_flKartCamDrift = 0.0f;
	m_flKartCamDriftVel = 0.0f;
	m_flKartCamReach = 1.0f;
	m_flKartCamReachVel = 0.0f;
	m_iKartCamSpawnCounter = 0;
	m_bKartCamLookBack = false;
	m_bKartCamActive = false;
	m_bKartCamTooClose = false;
	m_flKartCamBoost = 0.0f;
	m_flKartCamBoostEnd = 0.0f;
	m_flKartCamShakeTime = 0.0f;
	m_flKartCamSpeed = 0.0f;
	m_flKartCamSpeedVel = 0.0f;
	m_vecKartCamAirVel.Init();
	m_flKartCamDip = 0.0f;
	m_flKartCamDipVel = 0.0f;

	m_flKartSteerAngle = 0.0f;
	m_iKartBoneSteerFL = -1;
	m_nKartDriverModel = -1;
	m_pKartDriver = NULL;
	m_pKartBuffer = NULL;
	m_flKartDriverLean = 0.0f;
	m_flKartDriverLook = 0.0f;
	m_iKartBoneSteerFR = -1;
	m_iKartBoneSteeringWheel = -1;
	m_iKartBoneBody = -1;
	for ( int i = 0; i < KART_WHEEL_COUNT; ++i )
	{
		m_iKartBoneSpin[i] = -1;
		m_flKartWheelRadius[i] = 0.0f;
	}
	ResetKartBodyMotion();

	AddVar( &m_angEyeAngles, &m_iv_angEyeAngles, LATCH_SIMULATION_VAR );

	m_EntClientFlags |= ENTCLIENTFLAG_DONTUSEIK;
	m_blinkTimer.Invalidate();

	m_pFlashlightBeam = NULL;

	SuitPower_Initialize();
}

C_HL2MP_Player::~C_HL2MP_Player( void )
{
	ReleaseFlashlight();
	StopKartSounds();
	RemoveKartDriver();
	RemoveKartBuffer();
}

int C_HL2MP_Player::GetIDTarget() const
{
	return m_iIDEntIndex;
}

//-----------------------------------------------------------------------------
// Purpose: Update this client's target entity
//-----------------------------------------------------------------------------
void C_HL2MP_Player::UpdateIDTarget()
{
	if ( !IsLocalPlayer() )
		return;

	// Clear old target and find a new one
	m_iIDEntIndex = 0;

	// don't show IDs in chase spec mode
	if ( GetObserverMode() == OBS_MODE_CHASE || 
		 GetObserverMode() == OBS_MODE_DEATHCAM )
		 return;

	trace_t tr;
	Vector vecStart, vecEnd;
	VectorMA( MainViewOrigin(), 1500, MainViewForward(), vecEnd );
	VectorMA( MainViewOrigin(), 10,   MainViewForward(), vecStart );
	UTIL_TraceLine( vecStart, vecEnd, MASK_SOLID, this, COLLISION_GROUP_NONE, &tr );

	if ( !tr.startsolid && tr.DidHitNonWorldEntity() )
	{
		C_BaseEntity *pEntity = tr.m_pEnt;

		if ( pEntity && (pEntity != this) )
		{
			m_iIDEntIndex = pEntity->entindex();
		}
	}
}

void C_HL2MP_Player::TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr, CDmgAccumulator *pAccumulator )
{
	Vector vecOrigin = ptr->endpos - vecDir * 4;

	float flDistance = 0.0f;
	
	if ( info.GetAttacker() )
	{
		flDistance = (ptr->endpos - info.GetAttacker()->GetAbsOrigin()).Length();
	}

	if ( m_takedamage )
	{
		AddMultiDamage( info, this );

		int blood = BloodColor();
		
		CBaseEntity *pAttacker = info.GetAttacker();

		if ( pAttacker )
		{
			if ( HL2MPRules()->IsTeamplay() && pAttacker->InSameTeam( this ) == true )
				return;
		}

		if ( blood != DONT_BLEED )
		{
			SpawnBlood( vecOrigin, vecDir, blood, flDistance );// a little surface blood.
			TraceBleed( flDistance, vecDir, ptr, info.GetDamageType() );
		}
	}
}


C_HL2MP_Player* C_HL2MP_Player::GetLocalHL2MPPlayer()
{
	return (C_HL2MP_Player*)C_BasePlayer::GetLocalPlayer();
}

void C_HL2MP_Player::Initialize( void )
{
	m_headYawPoseParam = LookupPoseParameter( "head_yaw" );
	GetPoseParameterRange( m_headYawPoseParam, m_headYawMin, m_headYawMax );

	m_headPitchPoseParam = LookupPoseParameter( "head_pitch" );
	GetPoseParameterRange( m_headPitchPoseParam, m_headPitchMin, m_headPitchMax );

	CStudioHdr *hdr = GetModelPtr();
	if ( !hdr )
		return;

	for ( int i = 0; i < hdr->GetNumPoseParameters() ; i++ )
	{
		SetPoseParameter( hdr, i, 0.0 );
	}
}

CStudioHdr *C_HL2MP_Player::OnNewModel( void )
{
	CStudioHdr *hdr = BaseClass::OnNewModel();
	
	Initialize( );

	// Karts built with these bones (tools/blender/kart_rig.py); others stay rigid.
	m_iKartBoneSteerFL = LookupBone( "steer_fl" );
	m_iKartBoneSteerFR = LookupBone( "steer_fr" );
	m_iKartBoneSteeringWheel = LookupBone( "steering_wheel" );
	m_iKartBoneBody = LookupBone( "body" );

	// A wheel's radius is the height of its hub.
	static const char *s_pszSpinBones[KART_WHEEL_COUNT] = { "spin_fl", "spin_fr", "spin_rl", "spin_rr" };
	for ( int i = 0; i < KART_WHEEL_COUNT; ++i )
	{
		m_iKartBoneSpin[i] = LookupBone( s_pszSpinBones[i] );
		m_flKartWheelRadius[i] = 0.0f;
		if ( hdr && m_iKartBoneSpin[i] >= 0 )
		{
			matrix3x4_t matHub;
			MatrixInvert( hdr->pBone( m_iKartBoneSpin[i] )->poseToBone, matHub );
			m_flKartWheelRadius[i] = matHub[2][3];
		}
	}

	return hdr;
}

//-----------------------------------------------------------------------------
/**
 * Orient head and eyes towards m_lookAt.
 */
void C_HL2MP_Player::UpdateLookAt( void )
{
	// head yaw
	if (m_headYawPoseParam < 0 || m_headPitchPoseParam < 0)
		return;

	// orient eyes
	m_viewtarget = m_vLookAtTarget;

	// blinking
	if (m_blinkTimer.IsElapsed())
	{
		m_blinktoggle = !m_blinktoggle;
		m_blinkTimer.Start( RandomFloat( 1.5f, 4.0f ) );
	}

	// Figure out where we want to look in world space.
	QAngle desiredAngles;
	Vector to = m_vLookAtTarget - EyePosition();
	VectorAngles( to, desiredAngles );

	// Figure out where our body is facing in world space.
	QAngle bodyAngles( 0, 0, 0 );
	bodyAngles[YAW] = GetLocalAngles()[YAW];


	float flBodyYawDiff = bodyAngles[YAW] - m_flLastBodyYaw;
	m_flLastBodyYaw = bodyAngles[YAW];
	

	// Set the head's yaw.
	float desired = AngleNormalize( desiredAngles[YAW] - bodyAngles[YAW] );
	desired = clamp( desired, m_headYawMin, m_headYawMax );
	m_flCurrentHeadYaw = ApproachAngle( desired, m_flCurrentHeadYaw, 130 * gpGlobals->frametime );

	// Counterrotate the head from the body rotation so it doesn't rotate past its target.
	m_flCurrentHeadYaw = AngleNormalize( m_flCurrentHeadYaw - flBodyYawDiff );
	desired = clamp( desired, m_headYawMin, m_headYawMax );
	
	SetPoseParameter( m_headYawPoseParam, m_flCurrentHeadYaw );

	
	// Set the head's yaw.
	desired = AngleNormalize( desiredAngles[PITCH] );
	desired = clamp( desired, m_headPitchMin, m_headPitchMax );
	
	m_flCurrentHeadPitch = ApproachAngle( desired, m_flCurrentHeadPitch, 130 * gpGlobals->frametime );
	m_flCurrentHeadPitch = AngleNormalize( m_flCurrentHeadPitch );
	SetPoseParameter( m_headPitchPoseParam, m_flCurrentHeadPitch );
}

ConVar kart_debug( "kart_debug", "0", FCVAR_CHEAT, "Draw the kart debug overlay (speed, yaw, grounded, inputs...) top-left." );

void C_HL2MP_Player::ClientThink( void )
{
	bool bFoundViewTarget = false;
	
	Vector vForward;
	AngleVectors( GetLocalAngles(), &vForward );

	for( int iClient = 1; iClient <= gpGlobals->maxClients; ++iClient )
	{
		CBaseEntity *pEnt = UTIL_PlayerByIndex( iClient );
		if(!pEnt || !pEnt->IsPlayer())
			continue;

		if ( pEnt->entindex() == entindex() )
			continue;

		Vector vTargetOrigin = pEnt->GetAbsOrigin();
		Vector vMyOrigin =  GetAbsOrigin();

		Vector vDir = vTargetOrigin - vMyOrigin;
		
		if ( vDir.Length() > 128 ) 
			continue;

		VectorNormalize( vDir );

		if ( DotProduct( vForward, vDir ) < 0.0f )
			 continue;

		m_vLookAtTarget = pEnt->EyePosition();
		bFoundViewTarget = true;
		break;
	}

	if ( bFoundViewTarget == false )
	{
		m_vLookAtTarget = GetAbsOrigin() + vForward * 512;
	}

	UpdateIDTarget();

	UpdateKartSounds();
	UpdateKartSteering();
	UpdateKartBodyMotion();
	UpdateKartDriver();
	UpdateKartBuffer();
	UpdateKartSkidmarks();
	UpdateKartBoostFX();
	UpdateKartOffroadFX();
	UpdateKartDraftFX();

	if ( IsLocalPlayer() && kart_debug.GetBool() )
	{
		DrawKartDebugOverlay();
	}
}

// One labelled row of the kart debug overlay. Later milestones call this to add rows.
static int s_nKartDebugRow = 0;
static void DebugRow( const char *label, const char *fmt, ... )
{
	char value[256];
	va_list args;
	va_start( args, fmt );
	Q_vsnprintf( value, sizeof( value ), fmt, args );
	va_end( args );
	engine->Con_NPrintf( s_nKartDebugRow++, "%-12s %s", label, value );
}

void C_HL2MP_Player::DrawKartDebugOverlay( void )
{
	s_nKartDebugRow = 10;	// below cl_showpos / net_graph text
	Vector vecOrigin = GetAbsOrigin();

	DebugRow( "kart mode", "%s", m_bKartMode ? "on" : "off" );
	DebugRow( "speed", "%.1f", m_flKartSpeed );
	DebugRow( "side speed", "%.1f", m_flKartSideSpeed );
	DebugRow( "|velocity|", "%.1f", GetAbsVelocity().Length() );
	DebugRow( "kart yaw", "%.1f", m_flKartYaw );
	DebugRow( "camera yaw", "%.1f", m_flKartCamYaw );
	static const char *s_pszHitStates[KART_HIT_COUNT] = { "none", "spin-out", "stun" };
	int nHit = clamp( m_nKartHitState, 0, KART_HIT_COUNT - 1 );
	DebugRow( "hit", "%s %.2fs%s", s_pszHitStates[nHit], MAX( 0.0f, m_flKartHitEndTime - gpGlobals->curtime ),
		( nHit == KART_HIT_NONE && IsKartHitImmune() ) ? " (immune)" : "" );
	DebugRow( "grounded", "%s", ( GetFlags() & FL_ONGROUND ) ? "yes" : "no" );
	DebugRow( "ground normal", "%.2f %.2f %.2f", m_vecKartGroundNormal.x, m_vecKartGroundNormal.y, m_vecKartGroundNormal.z );
	DebugRow( "slope", "%.0f degrees", RAD2DEG( acosf( clamp( m_vecKartGroundNormal.z, -1.0f, 1.0f ) ) ) );
	int nSurface = KartGroundSurface( vecOrigin, this );
	DebugRow( "surface", "%s%s", KartSurfaceName( nSurface ),
		!KartIsOffroadSurface( nSurface ) ? "" : ( IsKartBoosting() ? " (off-road, ignored: boosting)" : " (off-road)" ) );
	DebugRow( "origin", "%.1f %.1f %.1f", vecOrigin.x, vecOrigin.y, vecOrigin.z );
	// The input the movement uses, and the usercmd move it comes from.
	DebugRow( "throttle", "%+.2f (move %+.0f of %.0f)", KartThrottleInput( m_flKartInputForward ), m_flKartInputForward, KART_FULL_MOVE );
	DebugRow( "steer", "%+.2f (move %+.0f of %.0f), applied %+.2f", KartSteerInput( m_flKartInputSide ), m_flKartInputSide, KART_FULL_MOVE, m_flKartSteerRamp );
	DebugRow( "pred errors", "set cl_showerror 1 to log them" );

	// Drift and boost state
	DebugRow( "drifting", "%s", m_nKartDriftDir > 0 ? "right" : ( m_nKartDriftDir < 0 ? "left" : "no" ) );
	DebugRow( "slip angle", "%.1f", m_flKartSlipAngle );
	DebugRow( "drift blend", "%.2f", m_flKartDriftBlend );
	DebugRow( "drift time", "%.2f", m_flKartDriftTime );
	DebugRow( "charge/tier", "%.2f / %d", m_flKartDriftCharge, m_nKartDriftTier );
	DebugRow( "boost left", "%.2f", MAX( 0.0f, m_flKartBoostEndTime - gpGlobals->curtime ) );
	DebugRow( "boost scale", "%.2f", IsKartBoosting() ? m_flKartBoostScale : 1.0f );
	DebugRow( "slipstream", "%s, charge %.2f / %.2f, bonus %s %.2fs", m_bKartInDraft ? "in" : "out",
		m_flKartDraftCharge, kart_draft_charge_time.GetFloat(), HasKartDraftBonus() ? "ON" : "off",
		MAX( 0.0f, m_flKartDraftEndTime - gpGlobals->curtime ) );
	DebugRow( "hop airtime", "%.2f", m_flKartHopTime );

	// Items
	if ( KartItem_IsValid( m_nKartItem ) && m_nKartItem != KART_ITEM_NONE )
	{
		DebugRow( "item", "%s x%d%s", KartItem_GetName( m_nKartItem ), m_nKartItemCount,
			m_nKartItem == KART_ITEM_BUFFER ? " (buffer held)" : "" );
	}
	else
	{
		DebugRow( "item", "none" );
	}
	if ( IsKartRouletteSpinning() )
	{
		DebugRow( "roulette", "%s, %.2fs left", KartItem_GetName( m_nKartRouletteItem ), m_flKartRouletteEnd - gpGlobals->curtime );
	}
	else
	{
		DebugRow( "roulette", "stopped (%s)", KartItem_GetName( m_nKartRouletteItem ) );
	}
	DebugRow( "live items", "see kart_debug_server" );

	// Race state
	CHL2MPRules *pRules = HL2MPRules();
	int nLaps = pRules ? pRules->GetKartLaps() : 0;
	int nRacers = pRules ? pRules->GetKartRacers() : 0;
	float flLapTime = ( m_nKartLap > 0 && !m_bKartFinished ) ? MAX( 0.0f, gpGlobals->curtime - m_flKartLapStartTime ) : 0.0f;
	DebugRow( "lap", "%d / %d", m_nKartLap, nLaps );
	DebugRow( "next cp", "%d", m_nKartNextCheckpoint );
	DebugRow( "progress", "%.3f", m_flKartProgress );
	DebugRow( "position", "%d / %d", m_nKartRacePosition, nRacers );
	DebugRow( "wrong way", "%s", m_bKartWrongWay ? "WRONG WAY" : "no" );
	DebugRow( "lap time", "%.2f", flLapTime );
	DebugRow( "best lap", "%.2f", m_flKartBestLap );
	DebugRow( "finished", "%s", m_bKartFinished ? "yes" : "no" );

	// Every kart player, for checking a second client or bots
	DebugRow( "players", "pos lap progress" );
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		C_HL2MP_Player *pKart = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		if ( !pKart || !pKart->IsInKart() )
			continue;
		DebugRow( pKart->GetPlayerName(), "%d  lap %d  %.3f%s", pKart->GetKartRacePosition(), pKart->GetKartLap(),
			pKart->GetKartProgress(), pKart->IsKartFinished() ? "  finished" : "" );
	}
}

// Top speed the engine pitch is mapped to: the replicated movement convar
// from kart_shareddefs, guarded against a nonsense server value.
static float KartEngineMaxSpeed( void )
{
	float flMaxSpeed = kart_max_speed.GetFloat();
	return ( flMaxSpeed > 0.0f ) ? flMaxSpeed : 650.0f;
}

// Racer kart axle geometry, for the Ackermann angles of the front wheels
// (assets_src/kart_racer/build_kart_racer.py: FRONT and REAR).
#define KART_STEER_WHEELBASE	72.0f
#define KART_STEER_TRACK		54.0f

//-----------------------------------------------------------------------------
// Purpose: Eases the drawn steering angle towards the steer input. The lock
//			shrinks with the turn rate at speed, as the kart turns less there.
//			In a drift the front wheels counter-steer, pointing out of the
//			turn along the slide: least when steering into the drift (the
//			tightest line), most when steering against it (the widest).
//-----------------------------------------------------------------------------
void C_HL2MP_Player::UpdateKartSteering( void )
{
	if ( !IsInKart() || !IsAlive() || IsDormant() )
	{
		m_flKartSteerAngle = 0.0f;
		return;
	}

	const float flLock = cl_kart_steer_angle.GetFloat();
	float flTarget;
	if ( m_nKartDriftDir != 0 )
	{
		float flInto = 0.15f, flNone = 0.5f, flAgainst = 0.9f;
		sscanf( cl_kart_steer_drift_counter.GetString(), "%f %f %f", &flInto, &flNone, &flAgainst );
		const float flToward = GetKartSteer() * m_nKartDriftDir;	// 1 into the drift, -1 against it
		const float flCounter = Lerp( fabs( flToward ), flNone, ( flToward > 0.0f ) ? flInto : flAgainst );
		flTarget = -m_nKartDriftDir * flCounter * flLock;
	}
	else
	{
		float flLow = MAX( kart_turn_rate_low.GetFloat(), 1.0f );
		float flSpeedScale = RemapValClamped( fabs( m_flKartSpeed ) / KartEngineMaxSpeed(), 0.0f, 1.0f, 1.0f, kart_turn_rate_high.GetFloat() / flLow );
		flTarget = GetKartSteer() * flLock * flSpeedScale;
	}

	float flBlend = clamp( gpGlobals->frametime * cl_kart_steer_speed.GetFloat(), 0.0f, 1.0f );
	m_flKartSteerAngle += ( flTarget - m_flKartSteerAngle ) * flBlend;
}

// Body motion springs: how many times a second they swing, and their damping
// (1 settles without overshoot).
#define KART_BODY_LEAN_FREQ		2.2f
#define KART_BODY_LEAN_DAMPING	0.6f
#define KART_BODY_SQUASH_FREQ		3.0f
#define KART_BODY_SQUASH_DAMPING	0.35f

#define KART_BODY_ACCEL_RATE	8.0f	// 1/s, how quickly the acceleration estimate follows the speed
#define KART_BODY_FALL_MIN		80.0f	// u/s: landings softer than this don't squash
#define KART_BODY_FALL_MAX		500.0f	// u/s: landings this hard squash by kart_body_squash
// Most degrees a wheel turns per frame. Its five spokes look alike every 72
// degrees, so from 36 on it would seem to roll backwards.
#define KART_WHEEL_MAX_STEP		26.0f

static void KartBodySpring( float &flPos, float &flVel, float flTarget, float flFreq, float flDamping, float flDelta )
{
	const float flOmega = 2.0f * M_PI_F * flFreq;
	const int nSteps = MAX( 1, Ceil2Int( flDelta * 120.0f ) );
	const float flStep = flDelta / nSteps;
	for ( int i = 0; i < nSteps; ++i )
	{
		flVel += ( ( flTarget - flPos ) * flOmega * flOmega - 2.0f * flDamping * flOmega * flVel ) * flStep;
		flPos += flVel * flStep;
	}
}

void C_HL2MP_Player::ResetKartBodyMotion( void )
{
	V_memset( &m_KartBodyRoll, 0, sizeof( m_KartBodyRoll ) );
	V_memset( &m_KartBodyPitch, 0, sizeof( m_KartBodyPitch ) );
	V_memset( &m_KartBodySquash, 0, sizeof( m_KartBodySquash ) );
	V_memset( m_flKartWheelAngle, 0, sizeof( m_flKartWheelAngle ) );
	m_flKartBodySpeed = 0.0f;
	m_flKartBodyFall = 0.0f;
	m_flKartBodyLandTime = 0.0f;
	m_bKartBodyInAir = false;
	m_bKartBodyActive = false;
}

//-----------------------------------------------------------------------------
// Purpose: Swings the drawn body and rolls the wheels of any kart on screen,
//			from what every client gets: speed, steer, drift and the ground
//			flag. Only drawn, never fed back into the movement or the camera.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::UpdateKartBodyMotion( void )
{
	if ( !IsInKart() || !IsAlive() || IsDormant() )
	{
		ResetKartBodyMotion();
		return;
	}

	if ( !m_bKartBodyActive )
	{
		ResetKartBodyMotion();
		m_flKartBodySpeed = m_flKartSpeed;
		m_bKartBodyActive = true;
	}

	const float flDelta = MIN( gpGlobals->frametime, 0.1f );
	if ( flDelta <= 0.0f )
		return;

	const bool bInAir = !( GetFlags() & FL_ONGROUND );

	// Roll: out of the turn, as a sprung body does. A drift counts as a full turn.
	float flRoll = 0.0f;
	if ( !bInAir )
	{
		const float flTurn = IsDrifting() ? m_nKartDriftDir : GetKartSteer();
		const float flLean = kart_body_roll.GetFloat() + ( IsDrifting() ? kart_body_drift_lean.GetFloat() : 0.0f );
		flRoll = -flTurn * flLean * RemapValClamped( fabs( m_flKartSpeed ), 0.0f, KartEngineMaxSpeed() * 0.6f, 0.0f, 1.0f );
	}
	KartBodySpring( m_KartBodyRoll.flPos, m_KartBodyRoll.flVel, flRoll, KART_BODY_LEAN_FREQ, KART_BODY_LEAN_DAMPING, flDelta );

	// Pitch: against the acceleration. The speed comes in steps, a tick or a
	// snapshot at a time; how far a smoothed one trails it evens them out.
	m_flKartBodySpeed += ( m_flKartSpeed - m_flKartBodySpeed ) * ( 1.0f - expf( -KART_BODY_ACCEL_RATE * flDelta ) );
	const float flAccel = ( m_flKartSpeed - m_flKartBodySpeed ) * KART_BODY_ACCEL_RATE;
	const float flFullAccel = MAX( kart_accel_low.GetFloat(), 1.0f );
	const float flPitch = -kart_body_pitch.GetFloat() * clamp( flAccel / flFullAccel, -1.0f, 1.0f );
	KartBodySpring( m_KartBodyPitch.flPos, m_KartBodyPitch.flVel, flPitch, KART_BODY_LEAN_FREQ, KART_BODY_LEAN_DAMPING, flDelta );

	// Squash: a kick on landing, harder the faster the kart fell. Other karts
	// are drawn a little in the past, but their flags are not: wait for the
	// drawn kart to come down too.
	if ( bInAir || m_flKartBodyLandTime > 0.0f )
	{
		Vector vecVelocity;
		EstimateAbsVelocity( vecVelocity );
		m_flKartBodyFall = MAX( m_flKartBodyFall, -vecVelocity.z );
	}
	if ( m_bKartBodyInAir && !bInAir && m_flKartBodyLandTime <= 0.0f )
	{
		m_flKartBodyLandTime = gpGlobals->curtime + ( IsLocalPlayer() ? 0.0f : GetClientInterpAmount() );
	}
	m_bKartBodyInAir = bInAir;
	if ( m_flKartBodyLandTime > 0.0f && gpGlobals->curtime >= m_flKartBodyLandTime )
	{
		// The speed that takes the resting spring to this peak.
		const float flPeak = kart_body_squash.GetFloat() * RemapValClamped( m_flKartBodyFall, KART_BODY_FALL_MIN, KART_BODY_FALL_MAX, 0.0f, 1.0f );
		const float flRatio = KART_BODY_SQUASH_DAMPING / sqrtf( 1.0f - KART_BODY_SQUASH_DAMPING * KART_BODY_SQUASH_DAMPING );
		m_KartBodySquash.flVel += flPeak * 2.0f * M_PI_F * KART_BODY_SQUASH_FREQ * expf( flRatio * acosf( KART_BODY_SQUASH_DAMPING ) );
		m_flKartBodyFall = 0.0f;
		m_flKartBodyLandTime = 0.0f;
	}
	KartBodySpring( m_KartBodySquash.flPos, m_KartBodySquash.flVel, 0.0f, KART_BODY_SQUASH_FREQ, KART_BODY_SQUASH_DAMPING, flDelta );

	// Wheels: roll by the distance driven.
	for ( int i = 0; i < KART_WHEEL_COUNT; ++i )
	{
		if ( m_flKartWheelRadius[i] <= 0.0f )
			continue;
		const float flTurn = RAD2DEG( m_flKartSpeed * flDelta / m_flKartWheelRadius[i] ) * kart_wheel_spin.GetFloat();
		m_flKartWheelAngle[i] = fmodf( m_flKartWheelAngle[i] + clamp( flTurn, -KART_WHEEL_MAX_STEP, KART_WHEEL_MAX_STEP ), 360.0f );
	}
}

//-----------------------------------------------------------------------------
// Purpose: The body motion in kart model space, and the squash that goes on
//			top of it. The body turns about the ground under the kart's middle.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::GetKartBodyMotion( matrix3x4_t &matMotion, float &flSquash ) const
{
	AngleMatrix( QAngle( m_KartBodyPitch.flPos, 0.0f, m_KartBodyRoll.flPos ), matMotion );
	flSquash = clamp( m_KartBodySquash.flPos, -0.5f, 0.5f );
}

void C_HL2MP_Player::GetKartBodyTransform( matrix3x4_t &matBody )
{
	AngleMatrix( GetRenderAngles(), GetRenderOrigin(), matBody );
	if ( m_iKartBoneBody < 0 )
		return;

	matrix3x4_t matKart, matMotion;
	float flSquash;
	MatrixCopy( matBody, matKart );
	GetKartBodyMotion( matMotion, flSquash );
	ConcatTransforms( matKart, matMotion, matBody );
}

//-----------------------------------------------------------------------------
// Purpose: Poses the kart's bones. The steering bones turn about their local Z
//			(up through each front wheel, along the steering column) by the
//			drawn steering angle; the front wheels follow Ackermann geometry,
//			the inner one turning more. The wheels roll about theirs, along
//			the axle. The body and what hangs off it then lean, pitch and
//			squash, over wheels that stay on the ground.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::BuildTransformations( CStudioHdr *pStudioHdr, Vector *pos, Quaternion q[], const matrix3x4_t& cameraTransform, int boneMask, CBoneBitList &boneComputed )
{
	if ( !IsInKart() || !pStudioHdr )
	{
		BaseClass::BuildTransformations( pStudioHdr, pos, q, cameraTransform, boneMask, boneComputed );
		return;
	}

	// Positive steer is right: a negative turn about an up axis.
	const float flAngle = m_flKartSteerAngle;
	float flLeft = 0.0f, flRight = 0.0f;
	if ( fabs( flAngle ) >= 0.01f )
	{
		const float flRadius = KART_STEER_WHEELBASE / tanf( DEG2RAD( fabs( flAngle ) ) );
		const float flInner = RAD2DEG( atanf( KART_STEER_WHEELBASE / MAX( flRadius - KART_STEER_TRACK * 0.5f, 1.0f ) ) );
		const float flOuter = RAD2DEG( atanf( KART_STEER_WHEELBASE / ( flRadius + KART_STEER_TRACK * 0.5f ) ) );
		flLeft = ( flAngle > 0.0f ) ? -flOuter : flInner;
		flRight = ( flAngle > 0.0f ) ? -flInner : flOuter;
	}

	const struct { int iBone; float flTurn; } turns[] =
	{
		{ m_iKartBoneSteerFL, flLeft },
		{ m_iKartBoneSteerFR, flRight },
		{ m_iKartBoneSteeringWheel, GetKartSteeringWheelTurn() },
		{ m_iKartBoneSpin[KART_WHEEL_FL], m_flKartWheelAngle[KART_WHEEL_FL] },
		{ m_iKartBoneSpin[KART_WHEEL_FR], m_flKartWheelAngle[KART_WHEEL_FR] },
		{ m_iKartBoneSpin[KART_WHEEL_RL], m_flKartWheelAngle[KART_WHEEL_RL] },
		{ m_iKartBoneSpin[KART_WHEEL_RR], m_flKartWheelAngle[KART_WHEEL_RR] },
	};
	const int nBones = pStudioHdr->numbones();
	for ( int i = 0; i < ARRAYSIZE( turns ); ++i )
	{
		const int iBone = turns[i].iBone;
		if ( iBone < 0 || iBone >= nBones || !( pStudioHdr->boneFlags( iBone ) & boneMask ) )
			continue;

		// In the parent's space, so that the bones below follow.
		Quaternion qTurn, qPosed;
		AngleQuaternion( QAngle( 0.0f, turns[i].flTurn, 0.0f ), qTurn );	// yaw: about local Z
		QuaternionMult( q[iBone], qTurn, qPosed );
		q[iBone] = qPosed;
	}

	BaseClass::BuildTransformations( pStudioHdr, pos, q, cameraTransform, boneMask, boneComputed );

	if ( m_iKartBoneBody < 0 || m_iKartBoneBody >= nBones )
		return;

	// Squashed about the ground and as much wider, then moved, all in the kart's space.
	matrix3x4_t matMotion, matSquash, matBody, matFromWorld, matTemp, matMove;
	float flSquash;
	GetKartBodyMotion( matMotion, flSquash );
	SetIdentityMatrix( matSquash );
	matSquash[0][0] = matSquash[1][1] = 1.0f + flSquash * 0.4f;
	matSquash[2][2] = 1.0f - flSquash;
	ConcatTransforms( matMotion, matSquash, matBody );
	ConcatTransforms( cameraTransform, matBody, matTemp );
	MatrixInvert( cameraTransform, matFromWorld );
	ConcatTransforms( matTemp, matFromWorld, matMove );

	bool bOnBody[MAXSTUDIOBONES] = {};
	for ( int i = 0; i < nBones; ++i )
	{
		const int iParent = pStudioHdr->boneParent( i );
		bOnBody[i] = ( i == m_iKartBoneBody ) || ( iParent >= 0 && bOnBody[iParent] );
		if ( !bOnBody[i] || !( pStudioHdr->boneFlags( i ) & boneMask ) )
			continue;

		matrix3x4_t matOld;
		MatrixCopy( GetBone( i ), matOld );
		ConcatTransforms( matMove, matOld, GetBoneForWrite( i ) );
	}
}

float C_HL2MP_Player::GetKartSteeringWheelTurn( void ) const
{
	return -m_flKartSteerAngle * cl_kart_steer_ratio.GetFloat();
}

// A "x y z" convar as a vector, in kart model space.
static Vector KartConVarVector( const ConVar &var )
{
	Vector vec( 0.0f, 0.0f, 0.0f );
	sscanf( var.GetString(), "%f %f %f", &vec.x, &vec.y, &vec.z );
	return vec;
}

//-----------------------------------------------------------------------------
// Purpose: The driver of a kart: a client-only copy of the player's model.
//			HL2MP's models (citizens and combine, all on the ValveBiped
//			skeleton) have no seated animation, so the driver takes its pose
//			from KART_DRIVER_ANIMS (assets_src/kart_driver/): the bone
//			rotations of its kart_drive_idle sequence, leaning into the turn
//			with its lean pose parameter and looking into it with its
//			head_yaw layer, go onto the model's own skeleton by bone name.
//			The pose is then moved onto the seat, the feet onto the pedals
//			and the palms onto the kart's grip_l/grip_r attachments, turning
//			with the steering wheel. Without those animations the idle pose
//			is posed in code instead: the upper body tilted and leaning, the
//			head turned and the wrists straight onto the grips.
//-----------------------------------------------------------------------------
enum
{
	KART_DRIVER_LEG_L,
	KART_DRIVER_LEG_R,
	KART_DRIVER_ARM_L,
	KART_DRIVER_ARM_R,
	KART_DRIVER_LIMBS
};

// Degrees KART_DRIVER_ANIMS's upper body leans at either end of its lean pose
// parameter (LEAN in build_kart_driver.py).
#define KART_DRIVER_ANIMS_LEAN	12.0f

class C_KartDriver : public C_BaseAnimating
{
	DECLARE_CLASS( C_KartDriver, C_BaseAnimating );
public:
	explicit C_KartDriver( C_HL2MP_Player *pKart );
	virtual ~C_KartDriver( void );

	virtual CStudioHdr *OnNewModel( void ) OVERRIDE;
	virtual bool ShouldDraw( void ) OVERRIDE;
	virtual int DrawModel( int flags ) OVERRIDE;
	virtual void BuildTransformations( CStudioHdr *pStudioHdr, Vector *pos, Quaternion q[], const matrix3x4_t& cameraTransform, int boneMask, CBoneBitList &boneComputed ) OVERRIDE;
	virtual void SetupWeights( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights ) OVERRIDE;

private:
	void LockAnims( void );
	void UnlockAnims( void );
	bool PoseFromAnims( CStudioHdr *pStudioHdr, Quaternion q[] );
	void PoseUpperBodyInCode( CStudioHdr *pStudioHdr, int boneMask, matrix3x4_t *pBones, const matrix3x4_t &matKart, const Vector &vecSeat );

	C_HL2MP_Player *m_pKart;	// owns this entity and removes it before it goes
	CStudioHdr *m_pAnims;	// KART_DRIVER_ANIMS; NULL when it isn't there
	MDLHandle_t m_hAnims;	// m_pAnims' model, locked in the model cache while m_pAnims is set
	int		m_iAnimsSequence;
	int		m_iAnimsLean;
	int		m_iAnimsHeadYaw;
	int		m_iAnimsBone[MAXSTUDIOBONES];	// each of the model's bones in m_pAnims, -1 for none
	int		m_iPelvis;
	int		m_iSpine;
	int		m_iHead;	// -1 when the model lacks one: the head then stays put
	int		m_iLimb[KART_DRIVER_LIMBS][3];	// thigh, calf, foot / upper arm, forearm, hand; -1 when the model lacks one
	int		m_iPalm[2];	// Anim_Attachment_LH/RH, where the hands hold the grips; -1 when the model lacks one
};

C_KartDriver::C_KartDriver( C_HL2MP_Player *pKart ) : m_pKart( pKart ), m_pAnims( NULL ), m_hAnims( MDLHANDLE_INVALID ), m_iAnimsSequence( -1 ),
	m_iAnimsLean( -1 ), m_iAnimsHeadYaw( -1 ), m_iPelvis( -1 ), m_iSpine( -1 ), m_iHead( -1 )
{
	m_iPalm[0] = m_iPalm[1] = -1;
	for ( int i = 0; i < MAXSTUDIOBONES; ++i )
	{
		m_iAnimsBone[i] = -1;
	}
}

C_KartDriver::~C_KartDriver( void )
{
	UnlockAnims();
}

//-----------------------------------------------------------------------------
// Purpose: Loads KART_DRIVER_ANIMS (precached by the server) and locks it in
//			the model cache, as C_BaseAnimating::LockStudioHdr does for an
//			entity's own model. m_pAnims points into the cache for as long as
//			the driver lives: without the lock the cache is free to throw the
//			data away under it.
//-----------------------------------------------------------------------------
void C_KartDriver::LockAnims( void )
{
	if ( m_pAnims )
		return;

	const model_t *pModel = modelinfo->GetModel( modelinfo->GetModelIndex( KART_DRIVER_ANIMS ) );
	MDLHandle_t hAnims = pModel ? modelinfo->GetCacheHandle( pModel ) : MDLHANDLE_INVALID;
	if ( hAnims == MDLHANDLE_INVALID )
		return;

	const studiohdr_t *pStudioHdr = mdlcache->LockStudioHdr( hAnims );
	if ( !pStudioHdr )
		return;

	m_hAnims = hAnims;
	m_pAnims = new CStudioHdr( pStudioHdr, mdlcache );
	if ( m_pAnims->GetVirtualModel() )
	{
		mdlcache->LockStudioHdr( VoidPtrToMDLHandle( pStudioHdr->VirtualModel() ) );
	}
}

void C_KartDriver::UnlockAnims( void )
{
	if ( !m_pAnims )
		return;

	if ( m_pAnims->GetVirtualModel() )
	{
		mdlcache->UnlockStudioHdr( VoidPtrToMDLHandle( m_pAnims->GetRenderHdr()->VirtualModel() ) );
	}
	delete m_pAnims;
	m_pAnims = NULL;
	mdlcache->UnlockStudioHdr( m_hAnims );
	m_hAnims = MDLHANDLE_INVALID;
}

CStudioHdr *C_KartDriver::OnNewModel( void )
{
	CStudioHdr *hdr = BaseClass::OnNewModel();

	static const char *s_pszLimbs[KART_DRIVER_LIMBS][3] =
	{
		{ "ValveBiped.Bip01_L_Thigh", "ValveBiped.Bip01_L_Calf", "ValveBiped.Bip01_L_Foot" },
		{ "ValveBiped.Bip01_R_Thigh", "ValveBiped.Bip01_R_Calf", "ValveBiped.Bip01_R_Foot" },
		{ "ValveBiped.Bip01_L_UpperArm", "ValveBiped.Bip01_L_Forearm", "ValveBiped.Bip01_L_Hand" },
		{ "ValveBiped.Bip01_R_UpperArm", "ValveBiped.Bip01_R_Forearm", "ValveBiped.Bip01_R_Hand" },
	};
	m_iPelvis = LookupBone( "ValveBiped.Bip01_Pelvis" );
	m_iSpine = LookupBone( "ValveBiped.Bip01_Spine" );
	m_iHead = LookupBone( "ValveBiped.Bip01_Head1" );
	for ( int i = 0; i < KART_DRIVER_LIMBS; ++i )
	{
		for ( int j = 0; j < 3; ++j )
		{
			m_iLimb[i][j] = LookupBone( s_pszLimbs[i][j] );
		}
	}
	m_iPalm[0] = LookupBone( "ValveBiped.Anim_Attachment_LH" );
	m_iPalm[1] = LookupBone( "ValveBiped.Anim_Attachment_RH" );

	if ( !m_pAnims )
	{
		LockAnims();
		if ( m_pAnims )
		{
			m_iAnimsSequence = ::LookupSequence( m_pAnims, "kart_drive_idle" );
			m_iAnimsLean = LookupPoseParameter( m_pAnims, "lean" );
			m_iAnimsHeadYaw = LookupPoseParameter( m_pAnims, "head_yaw" );
		}
	}

	// Bones the animations' bone setup skips (not flagged as used) would come
	// out of it uninitialized: those keep the model's own pose.
	const int nBones = hdr ? MIN( hdr->numbones(), MAXSTUDIOBONES ) : 0;
	for ( int i = 0; i < nBones; ++i )
	{
		int iAnimsBone = m_pAnims ? Studio_BoneIndexByName( m_pAnims, hdr->pBone( i )->pszName() ) : -1;
		if ( iAnimsBone >= 0 && !( m_pAnims->boneFlags( iAnimsBone ) & BONE_USED_BY_ANYTHING ) )
		{
			iAnimsBone = -1;
		}
		m_iAnimsBone[i] = iAnimsBone;
	}

	return hdr;
}

bool C_KartDriver::ShouldDraw( void )
{
	return m_pKart && m_pKart->ShouldDraw();
}

int C_KartDriver::DrawModel( int flags )
{
	// Hidden with the kart when the chase camera is pulled inside it.
	if ( m_pKart && m_pKart->IsKartCamTooClose() && m_pKart->IsLocalPlayer() && !( flags & STUDIO_SHADOWDEPTHTEXTURE ) )
		return 0;

	return BaseClass::DrawModel( flags );
}

//-----------------------------------------------------------------------------
// Purpose: A neutral face. The player models have facial flexes, and the
//			engine hands over uninitialized flex weights that only C_BaseFlex
//			fills in: left as they are, they throw the face's vertices across
//			the screen.
//-----------------------------------------------------------------------------
void C_KartDriver::SetupWeights( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights )
{
	BaseClass::SetupWeights( pBoneToWorld, nFlexWeightCount, pFlexWeights, pFlexDelayedWeights );

	if ( pFlexWeights && nFlexWeightCount > 0 )
	{
		memset( pFlexWeights, 0, nFlexWeightCount * sizeof( float ) );
	}
	if ( pFlexDelayedWeights && nFlexWeightCount > 0 )
	{
		memset( pFlexDelayedWeights, 0, nFlexWeightCount * sizeof( float ) );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Takes the local bone rotations from kart_drive_idle, leaning and
//			looking into the turn. The model keeps its own bone lengths.
//			Returns false when the animations aren't there.
//-----------------------------------------------------------------------------
bool C_KartDriver::PoseFromAnims( CStudioHdr *pStudioHdr, Quaternion q[] )
{
	if ( !m_pKart || !m_pAnims || m_iAnimsSequence < 0 || pStudioHdr->numbones() > MAXSTUDIOBONES )
		return false;

	float flPoses[MAXSTUDIOPOSEPARAM] = {};
	for ( int i = 0; i < m_pAnims->GetNumPoseParameters(); ++i )
	{
		Studio_SetPoseParameter( m_pAnims, i, 0.0f, flPoses[i] );
	}
	if ( m_iAnimsLean >= 0 )
	{
		float flLean = m_pKart->GetKartDriverLean() * cl_kart_driver_lean.GetFloat() / KART_DRIVER_ANIMS_LEAN;
		Studio_SetPoseParameter( m_pAnims, m_iAnimsLean, clamp( flLean, -1.0f, 1.0f ), flPoses[m_iAnimsLean] );
	}
	if ( m_iAnimsHeadYaw >= 0 )
	{
		// head_yaw is positive to the left.
		float flYaw = -m_pKart->GetKartDriverLook() * cl_kart_driver_look.GetFloat();
		Studio_SetPoseParameter( m_pAnims, m_iAnimsHeadYaw, flYaw, flPoses[m_iAnimsHeadYaw] );
	}

	Vector posAnims[MAXSTUDIOBONES];
	Quaternion qAnims[MAXSTUDIOBONES];
	IBoneSetup boneSetup( m_pAnims, BONE_USED_BY_ANYTHING, flPoses );
	boneSetup.InitPose( posAnims, qAnims );
	boneSetup.AccumulatePose( posAnims, qAnims, m_iAnimsSequence, 0.0f, 1.0f, gpGlobals->curtime, NULL );

	for ( int i = 0; i < pStudioHdr->numbones(); ++i )
	{
		if ( m_iAnimsBone[i] >= 0 )
		{
			q[i] = qAnims[m_iAnimsBone[i]];
		}
	}
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Without the animations: the upper body (the spine and everything on
//			it) tilts forward and leans into the turn about the pelvis, and
//			the head turns to look into it.
//-----------------------------------------------------------------------------
void C_KartDriver::PoseUpperBodyInCode( CStudioHdr *pStudioHdr, int boneMask, matrix3x4_t *pBones, const matrix3x4_t &matKart, const Vector &vecSeat )
{
	const int nBones = pStudioHdr->numbones();
	Vector vecForward, vecLeft, vecUp;
	MatrixGetColumn( matKart, 0, vecForward );
	MatrixGetColumn( matKart, 1, vecLeft );
	MatrixGetColumn( matKart, 2, vecUp );

	// Positive turns about the left axis pitch forward, about the forward
	// axis roll right.
	matrix3x4_t matTilt, matLean, matUpper;
	MatrixBuildRotationAboutAxis( vecLeft, cl_kart_driver_tilt.GetFloat(), matTilt );
	MatrixBuildRotationAboutAxis( vecForward, m_pKart->GetKartDriverLean() * cl_kart_driver_lean.GetFloat(), matLean );
	ConcatTransforms( matLean, matTilt, matUpper );
	Vector vecPivot;
	VectorRotate( vecSeat, matUpper, vecPivot );
	MatrixSetColumn( vecSeat - vecPivot, 3, matUpper );

	bool bUpper[MAXSTUDIOBONES];
	for ( int i = 0; i < nBones; ++i )
	{
		int iParent = pStudioHdr->boneParent( i );
		bUpper[i] = ( i == m_iSpine ) || ( iParent >= 0 && bUpper[iParent] );
		if ( bUpper[i] )
		{
			matrix3x4_t matOld;
			MatrixCopy( pBones[i], matOld );
			ConcatTransforms( matUpper, matOld, pBones[i] );
		}
	}

	// The head (and anything on it) turns about the upper body's up axis.
	// Positive turns about up are to the left.
	if ( m_iHead >= 0 && ( pStudioHdr->boneFlags( m_iHead ) & boneMask ) )
	{
		Vector vecUpperUp, vecHead;
		VectorRotate( vecUp, matUpper, vecUpperUp );
		MatrixPosition( pBones[m_iHead], vecHead );
		matrix3x4_t matLook;
		MatrixBuildRotationAboutAxis( vecUpperUp, -m_pKart->GetKartDriverLook() * cl_kart_driver_look.GetFloat(), matLook );
		VectorRotate( vecHead, matLook, vecPivot );
		MatrixSetColumn( vecHead - vecPivot, 3, matLook );

		bool bHead[MAXSTUDIOBONES];
		for ( int i = 0; i < nBones; ++i )
		{
			int iParent = pStudioHdr->boneParent( i );
			bHead[i] = ( i == m_iHead ) || ( iParent >= 0 && bHead[iParent] );
			if ( bHead[i] )
			{
				matrix3x4_t matOld;
				MatrixCopy( pBones[i], matOld );
				ConcatTransforms( matLook, matOld, pBones[i] );
			}
		}
	}
}

void C_KartDriver::BuildTransformations( CStudioHdr *pStudioHdr, Vector *pos, Quaternion q[], const matrix3x4_t& cameraTransform, int boneMask, CBoneBitList &boneComputed )
{
	const bool bAnimated = PoseFromAnims( pStudioHdr, q );

	BaseClass::BuildTransformations( pStudioHdr, pos, q, cameraTransform, boneMask, boneComputed );

	const int nBones = pStudioHdr->numbones();
	if ( !m_pKart || nBones > MAXSTUDIOBONES )
		return;

	// Every bone posed here must have been set up for this mask.
	if ( m_iPelvis < 0 || m_iSpine < 0 || !( pStudioHdr->boneFlags( m_iPelvis ) & boneMask ) || !( pStudioHdr->boneFlags( m_iSpine ) & boneMask ) )
		return;
	for ( int i = 0; i < KART_DRIVER_LIMBS; ++i )
	{
		for ( int j = 0; j < 3; ++j )
		{
			if ( m_iLimb[i][j] < 0 || !( pStudioHdr->boneFlags( m_iLimb[i][j] ) & boneMask ) )
				return;
		}
	}

	int iGrip[2] = { m_pKart->LookupAttachment( "grip_l" ), m_pKart->LookupAttachment( "grip_r" ) };
	matrix3x4_t matGrip[2];
	if ( iGrip[0] <= 0 || iGrip[1] <= 0 || !m_pKart->GetAttachment( iGrip[0], matGrip[0] ) || !m_pKart->GetAttachment( iGrip[1], matGrip[1] ) )
		return;

	matrix3x4_t *pBones = m_BoneAccessor.GetBoneArrayForWrite();

	matrix3x4_t matKart;
	m_pKart->GetKartBodyTransform( matKart );
	Vector vecLeft, vecUp;
	MatrixGetColumn( matKart, 1, vecLeft );
	MatrixGetColumn( matKart, 2, vecUp );

	// Onto the seat: move the whole pose so the pelvis is there.
	Vector vecSeat, vecPelvis;
	VectorTransform( KartConVarVector( cl_kart_driver_seat ), matKart, vecSeat );
	MatrixPosition( pBones[m_iPelvis], vecPelvis );
	const Vector vecShift = vecSeat - vecPelvis;
	for ( int i = 0; i < nBones; ++i )
	{
		for ( int k = 0; k < 3; ++k )
		{
			pBones[i][k][3] += vecShift[k];
		}
	}

	if ( !bAnimated )
	{
		PoseUpperBodyInCode( pStudioHdr, boneMask, pBones, matKart, vecSeat );
	}

	matrix3x4_t matBefore[MAXSTUDIOBONES];
	memcpy( matBefore, pBones, nBones * sizeof( matrix3x4_t ) );

	// Feet on the pedals, knees up; hands on the grips, elbows out and down.
	Vector vecFeet = KartConVarVector( cl_kart_driver_feet );
	Vector vecTarget[KART_DRIVER_LIMBS], vecBend[KART_DRIVER_LIMBS];
	VectorTransform( Vector( vecFeet.x, vecFeet.y, vecFeet.z ), matKart, vecTarget[KART_DRIVER_LEG_L] );
	VectorTransform( Vector( vecFeet.x, -vecFeet.y, vecFeet.z ), matKart, vecTarget[KART_DRIVER_LEG_R] );
	vecBend[KART_DRIVER_LEG_L] = vecBend[KART_DRIVER_LEG_R] = vecUp;
	vecBend[KART_DRIVER_ARM_L] = ( vecLeft - vecUp ).Normalized();
	vecBend[KART_DRIVER_ARM_R] = ( -vecLeft - vecUp ).Normalized();

	// Animated hands keep their grip: they turn with the steering wheel about
	// its column (the grips' Z axis), with the palm on the grip. Otherwise the
	// wrist goes onto the grip.
	matrix3x4_t matHand[2];
	for ( int k = 0; k < 2; ++k )
	{
		Vector vecGrip;
		MatrixPosition( matGrip[k], vecGrip );
		vecTarget[KART_DRIVER_ARM_L + k] = vecGrip;
		if ( !bAnimated )
			continue;

		const int iHand = m_iLimb[KART_DRIVER_ARM_L + k][2];
		Vector vecColumn, vecWrist, vecPalm, vecOffset;
		MatrixGetColumn( matGrip[k], 2, vecColumn );
		VectorNormalize( vecColumn );	// the body's squash stretches it
		matrix3x4_t matTurn;
		MatrixBuildRotationAboutAxis( vecColumn, m_pKart->GetKartSteeringWheelTurn(), matTurn );
		MatrixPosition( pBones[iHand], vecWrist );
		vecPalm = vecWrist;
		if ( m_iPalm[k] >= 0 && ( pStudioHdr->boneFlags( m_iPalm[k] ) & boneMask ) )
		{
			MatrixPosition( pBones[m_iPalm[k]], vecPalm );
		}
		VectorRotate( vecWrist - vecPalm, matTurn, vecOffset );
		vecTarget[KART_DRIVER_ARM_L + k] += vecOffset;
		ConcatTransforms( matTurn, pBones[iHand], matHand[k] );
	}

	bool bMoved[MAXSTUDIOBONES] = {};
	for ( int i = 0; i < KART_DRIVER_LIMBS; ++i )
	{
		const int *iBone = m_iLimb[i];
		Vector vecJoint;
		MatrixPosition( pBones[iBone[1]], vecJoint );
		if ( !Studio_SolveIK( iBone[0], iBone[1], iBone[2], vecTarget[i], vecJoint, vecBend[i], pBones ) )
			continue;

		if ( i == KART_DRIVER_ARM_L || i == KART_DRIVER_ARM_R )
		{
			Vector vecForearm, vecHand;
			MatrixPosition( pBones[iBone[1]], vecForearm );
			MatrixPosition( pBones[iBone[2]], vecHand );
			if ( bAnimated )
			{
				MatrixCopy( matHand[i - KART_DRIVER_ARM_L], pBones[iBone[2]] );
				MatrixSetColumn( vecHand, 3, pBones[iBone[2]] );
			}
			else
			{
				// A straight wrist, carrying on from the forearm.
				Studio_AlignIKMatrix( pBones[iBone[2]], vecHand - vecForearm );
			}
		}
		bMoved[iBone[0]] = bMoved[iBone[1]] = bMoved[iBone[2]] = true;
	}

	// Everything hanging off the posed limbs (twist bones, fingers, toes)
	// follows its parent.
	for ( int i = 0; i < nBones; ++i )
	{
		int iParent = pStudioHdr->boneParent( i );
		if ( bMoved[i] || iParent < 0 || !bMoved[iParent] )
			continue;

		matrix3x4_t matParentInv, matLocal;
		MatrixInvert( matBefore[iParent], matParentInv );
		ConcatTransforms( matParentInv, matBefore[i], matLocal );
		ConcatTransforms( pBones[iParent], matLocal, pBones[i] );
		bMoved[i] = true;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Keeps the driver in the kart: created for karts with grips once the
//			server has picked a model, replaced when the model changes, gone
//			with the kart. Eases the lean towards the turn, which grows with
//			speed: into the drift while drifting, else the way it is steering.
//			The head looks the same way at any speed.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::UpdateKartDriver( void )
{
	const model_t *pModel = ( m_nKartDriverModel > 0 ) ? modelinfo->GetModel( m_nKartDriverModel ) : NULL;
	if ( !pModel || !cl_kart_driver.GetBool() || !IsInKart() || !IsAlive() || IsDormant()
		|| LookupAttachment( "grip_l" ) <= 0 || LookupAttachment( "grip_r" ) <= 0 )
	{
		RemoveKartDriver();
		m_flKartDriverLean = 0.0f;
		m_flKartDriverLook = 0.0f;
		return;
	}

	float flTurn = ( m_nKartDriftDir != 0 ) ? m_nKartDriftDir : GetKartSteer();
	float flTarget = flTurn * RemapValClamped( fabs( m_flKartSpeed ), 0.0f, KartEngineMaxSpeed() * 0.5f, 0.0f, 1.0f );
	float flBlend = clamp( gpGlobals->frametime * cl_kart_steer_speed.GetFloat() * 0.5f, 0.0f, 1.0f );
	m_flKartDriverLean += ( flTarget - m_flKartDriverLean ) * flBlend;
	m_flKartDriverLook += ( flTurn - m_flKartDriverLook ) * flBlend;

	if ( m_pKartDriver && m_pKartDriver->GetModel() != pModel )
	{
		RemoveKartDriver();
	}

	if ( !m_pKartDriver )
	{
		C_KartDriver *pDriver = new C_KartDriver( this );
		if ( !pDriver->InitializeAsClientEntity( modelinfo->GetModelName( pModel ), RENDER_GROUP_OPAQUE_ENTITY ) )
		{
			pDriver->Release();
			return;
		}

		int iSequence = pDriver->SelectWeightedSequence( ACT_HL2MP_IDLE );
		pDriver->SetSequence( ( iSequence >= 0 ) ? iSequence : 0 );
		pDriver->SetCycle( 0.0f );
		pDriver->SetPlaybackRate( 0.0f );
		m_pKartDriver = pDriver;
	}

	matrix3x4_t matBody;
	QAngle angBody;
	Vector vecBody;
	GetKartBodyTransform( matBody );
	MatrixAngles( matBody, angBody, vecBody );
	m_pKartDriver->SetAbsOrigin( vecBody );
	m_pKartDriver->SetAbsAngles( angBody );
	m_pKartDriver->UpdateVisibility();
}

void C_HL2MP_Player::RemoveKartDriver( void )
{
	if ( m_pKartDriver )
	{
		m_pKartDriver->Release();
		m_pKartDriver = NULL;
	}
}

//-----------------------------------------------------------------------------
// Buffer shield: a client-only model of a glowing ring around a kart while its
// Buffer is up (KartItem_GetModel( KART_ITEM_BUFFER ), additive and scrolling).
// It blinks for the last KART_BUFFER_BLINK_TIME seconds before it runs out.
//-----------------------------------------------------------------------------
#define KART_BUFFER_BLINK_TIME	1.5f
#define KART_BUFFER_BLINK_RATE	8.0f	// blinks per second

class C_KartBuffer : public C_BaseAnimating
{
	DECLARE_CLASS( C_KartBuffer, C_BaseAnimating );
public:
	explicit C_KartBuffer( C_HL2MP_Player *pKart ) : m_pKart( pKart ) {}

	virtual bool ShouldDraw( void ) OVERRIDE;
	virtual ShadowType_t ShadowCastType( void ) OVERRIDE { return SHADOWS_NONE; }

private:
	C_HL2MP_Player *m_pKart;	// owns this entity and removes it before it goes
};

bool C_KartBuffer::ShouldDraw( void )
{
	if ( !m_pKart || !m_pKart->ShouldDraw() || !m_pKart->HasKartBuffer() )
		return false;

	// Hidden with the kart when the chase camera is pulled inside it.
	if ( m_pKart->IsKartCamTooClose() && m_pKart->IsLocalPlayer() )
		return false;

	float flLeft = m_pKart->GetKartBufferEndTime() - gpGlobals->curtime;
	if ( flLeft < KART_BUFFER_BLINK_TIME )
		return fmodf( flLeft * KART_BUFFER_BLINK_RATE, 1.0f ) >= 0.5f;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Creates the shield while the kart's Buffer is up, keeps it around
//			the kart and removes it once the Buffer is gone.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::UpdateKartBuffer( void )
{
	if ( !HasKartBuffer() || !IsInKart() || !IsAlive() || IsDormant() )
	{
		RemoveKartBuffer();
		return;
	}

	if ( !m_pKartBuffer )
	{
		C_KartBuffer *pBuffer = new C_KartBuffer( this );
		if ( !pBuffer->InitializeAsClientEntity( KartItem_GetModel( KART_ITEM_BUFFER ), RENDER_GROUP_TRANSLUCENT_ENTITY ) )
		{
			pBuffer->Release();
			return;
		}

		m_pKartBuffer = pBuffer;
	}

	QAngle angles( 0.0f, GetRenderAngles()[YAW], 0.0f );
	Vector vecCenter;
	VectorRotate( ( KART_HULL_MIN + KART_HULL_MAX ) * 0.5f, angles, vecCenter );
	m_pKartBuffer->SetAbsOrigin( GetRenderOrigin() + vecCenter );
	m_pKartBuffer->SetAbsAngles( angles );
	m_pKartBuffer->UpdateVisibility();
}

void C_HL2MP_Player::RemoveKartBuffer( void )
{
	if ( m_pKartBuffer )
	{
		m_pKartBuffer->Release();
		m_pKartBuffer = NULL;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Engine idle loop pitched by speed, plus a rev loop that fades in
//			on throttle. Runs for every kart player the client knows about.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::UpdateKartSounds( void )
{
	if ( !IsInKart() || !IsAlive() || IsDormant() )
	{
		StopKartSounds();
		return;
	}

	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();

	float flSpeed = fabs( m_flKartSpeed );
	float flPitch = RemapValClamped( flSpeed, 0.0f, KartEngineMaxSpeed(), kart_engine_pitch_min.GetFloat(), kart_engine_pitch_max.GetFloat() );

	if ( !m_pKartEngineIdle )
	{
		CPASAttenuationFilter filter( this );
		m_pKartEngineIdle = controller.SoundCreate( filter, entindex(), "Kart.EngineIdle" );
		controller.Play( m_pKartEngineIdle, 1.0f, flPitch );
	}

	if ( !m_pKartEngineRev )
	{
		CPASAttenuationFilter filter( this );
		m_pKartEngineRev = controller.SoundCreate( filter, entindex(), "Kart.EngineRev" );
		controller.Play( m_pKartEngineRev, 0.0f, flPitch );
	}

	// Throttle: the local player has its buttons; for everyone else, speed going up.
	bool bThrottle;
	if ( IsLocalPlayer() )
	{
		bThrottle = ( m_nButtons & IN_FORWARD ) != 0;
	}
	else
	{
		bThrottle = flSpeed > m_flKartSoundLastSpeed + 0.5f;
	}
	m_flKartSoundLastSpeed = flSpeed;

	controller.SoundChangePitch( m_pKartEngineIdle, flPitch, 0.1f );
	controller.SoundChangePitch( m_pKartEngineRev, flPitch, 0.1f );
	controller.SoundChangeVolume( m_pKartEngineIdle, bThrottle ? 0.6f : 1.0f, 0.25f );
	controller.SoundChangeVolume( m_pKartEngineRev, bThrottle ? 1.0f : 0.0f, 0.25f );

	// Skid screech: starts on drift entry, louder the further the kart slides
	// sideways, fades out when the drift ends.
	if ( IsDrifting() )
	{
		float flMaxSlip = MAX( kart_drift_slip_angle.GetFloat(), 1.0f );
		float flSkidVolume = RemapValClamped( fabs( GetKartSkidSlipAngle() ), 0.0f, flMaxSlip, 0.2f, 1.0f );

		if ( !m_pKartSkid )
		{
			CPASAttenuationFilter filter( this );
			m_pKartSkid = controller.SoundCreate( filter, entindex(), "Kart.Skid" );
			controller.Play( m_pKartSkid, 0.0f, 100 );
		}

		controller.SoundChangeVolume( m_pKartSkid, flSkidVolume, 0.1f );
	}
	else if ( m_pKartSkid )
	{
		controller.SoundFadeOut( m_pKartSkid, 0.15f, true );
		m_pKartSkid = NULL;
	}
}

//-----------------------------------------------------------------------------
// Purpose: The drift slip angle in degrees. The local player has it predicted;
//			for everyone else it isn't networked, so it comes from the
//			networked kart heading against the interpolated velocity.
//-----------------------------------------------------------------------------
float C_HL2MP_Player::GetKartSkidSlipAngle( void )
{
	if ( IsLocalPlayer() )
		return m_flKartSlipAngle;

	Vector vecVelocity;
	EstimateAbsVelocity( vecVelocity );
	vecVelocity.z = 0.0f;
	if ( vecVelocity.LengthSqr() < 50.0f * 50.0f )
		return 0.0f;

	return AngleDiff( m_flKartYaw, UTIL_VecToYaw( vecVelocity ) );
}

void C_HL2MP_Player::StopKartSounds( void )
{
	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();

	if ( m_pKartEngineIdle )
	{
		controller.SoundDestroy( m_pKartEngineIdle );
		m_pKartEngineIdle = NULL;
	}

	if ( m_pKartEngineRev )
	{
		controller.SoundDestroy( m_pKartEngineRev );
		m_pKartEngineRev = NULL;
	}

	if ( m_pKartSkid )
	{
		controller.SoundDestroy( m_pKartSkid );
		m_pKartSkid = NULL;
	}

	m_flKartSoundLastSpeed = 0.0f;
}

// The skid decals are 512 px long at $decalscale .5: 256 units, centred on
// where they are shot. Shooting them half that behind the wheel keeps the mark
// from reaching ahead of the kart.
#define KART_SKIDMARK_HALF_LENGTH	128.0f

//-----------------------------------------------------------------------------
// Purpose: Every kart_skidmark_interval units a drifting kart travels, a tire
//			mark under each rear wheel, along the direction of travel.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::UpdateKartSkidmarks( void )
{
	if ( !kart_skidmarks.GetBool() || !r_decals.GetBool() || !IsInKart() || !IsAlive() || IsDormant() || !IsDrifting() )
	{
		m_bKartSkidActive = false;
		return;
	}

	Vector vecOrigin = GetAbsOrigin();
	if ( !m_bKartSkidActive )
	{
		// Drift entry: the first marks go down straight away.
		m_bKartSkidActive = true;
		m_vecKartSkidLastPos = vecOrigin;
		m_flKartSkidDist = MAX( kart_skidmark_interval.GetFloat(), 1.0f );
	}
	else
	{
		m_flKartSkidDist += ( vecOrigin - m_vecKartSkidLastPos ).Length2D();
		m_vecKartSkidLastPos = vecOrigin;
	}

	if ( m_flKartSkidDist < MAX( kart_skidmark_interval.GetFloat(), 1.0f ) )
		return;

	Vector vecDir;
	EstimateAbsVelocity( vecDir );
	vecDir.z = 0.0f;
	if ( VectorNormalize( vecDir ) < 1.0f )
		return;

	m_flKartSkidDist = 0.0f;
	ShootKartSkidmark( "wheel_rl", 1.0f, vecDir );
	ShootKartSkidmark( "wheel_rr", -1.0f, vecDir );
}

//-----------------------------------------------------------------------------
// Purpose: One tire mark on the ground under a rear wheel. The wheel comes
//			from its attachment; models without one use a corner of the kart
//			hull (flSide +1 is left, -1 right).
//-----------------------------------------------------------------------------
void C_HL2MP_Player::ShootKartSkidmark( const char *pszAttachment, float flSide, const Vector &vecDir )
{
	Vector vecWheel;
	QAngle angWheel;
	int iAttachment = LookupAttachment( pszAttachment );
	if ( iAttachment <= 0 || !GetAttachment( iAttachment, vecWheel, angWheel ) )
	{
		Vector vecForward, vecLeft;
		AngleVectors( QAngle( 0, m_flKartYaw, 0 ), &vecForward, &vecLeft, NULL );
		vecLeft.Negate();
		vecWheel = GetAbsOrigin() + vecForward * ( KART_HULL_MIN.x * 0.75f ) + vecLeft * ( flSide * KART_HULL_MAX.y * 0.75f );
	}

	// Short trace: an airborne kart leaves no mark.
	trace_t tr;
	UTIL_TraceLine( vecWheel + Vector( 0, 0, 16 ), vecWheel - Vector( 0, 0, 24 ), MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &tr );
	if ( tr.fraction == 1.0f || tr.startsolid || !tr.m_pEnt || tr.plane.normal.z < 0.7f )
		return;

	C_BaseEntity *pHit = tr.m_pEnt;
	if ( !pHit->GetModel() || modelinfo->GetModelType( pHit->GetModel() ) != mod_brush )
		return;

	static const char *s_pszSkidDecals[] = { "decals/decal_skidmark01", "decals/decal_skidmark02" };
	int iDecal = effects->Draw_DecalIndexFromName( (char *)s_pszSkidDecals[ RandomInt( 0, ARRAYSIZE( s_pszSkidDecals ) - 1 ) ] );
	if ( iDecal < 0 )
		return;

	// The decal textures are long in V: putting S across the direction of
	// travel lays the streak along it.
	Vector vecRight = CrossProduct( vecDir, tr.plane.normal );
	if ( VectorNormalize( vecRight ) < 0.001f )
		return;

	Vector vecPos = tr.endpos - vecDir * KART_SKIDMARK_HALF_LENGTH;
	effects->DecalShoot( iDecal, pHit->entindex(), pHit->GetModel(), pHit->GetAbsOrigin(), pHit->GetAbsAngles(), vecPos, &vecRight, 0 );
}

// Exhaust and spark emission rates, particles per second (sparks per rear wheel).
#define KART_EXHAUST_RATE		60.0f
#define KART_SPARK_RATE_BASE	20.0f
#define KART_SPARK_RATE_TIER	15.0f
// Most particles one think may emit, so a hitch doesn't dump a burst.
#define KART_FX_MAX_PER_THINK	6

// Mini-turbo spark colors by drift tier (index 0 unused): ice blue, amber, magenta.
static const color24 s_KartSparkColors[] =
{
	{ 255, 255, 255 },
	{ 90, 180, 255 },
	{ 255, 160, 40 },
	{ 255, 60, 200 },
};

//-----------------------------------------------------------------------------
// Purpose: Boost flame at the exhaust while boosting, and sparks at the rear
//			wheels colored by the mini-turbo tier while drifting. Both come
//			from networked state, so remote karts get them too. The particles
//			live a fraction of a second: when the boost or drift ends (or the
//			kart dies, respawns or leaves the PVS) the emission stops and the
//			effect is gone a moment later.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::UpdateKartBoostFX( void )
{
	bool bActive = kart_boost_fx.GetBool() && IsInKart() && IsAlive() && !IsDormant();
	bool bExhaust = bActive && IsKartBoosting();
	bool bSparks = bActive && IsDrifting() && GetKartDriftTier() > 0;

	if ( !bExhaust )
		m_flKartExhaustAccum = 0.0f;
	if ( !bSparks )
		m_flKartSparkAccum = 0.0f;
	if ( !bExhaust && !bSparks )
		return;

	if ( !m_pKartFXEmitter )
	{
		m_pKartFXEmitter = CSimpleEmitter::Create( "C_HL2MP_Player::KartBoostFX" );
		if ( !m_pKartFXEmitter )
			return;
	}
	m_pKartFXEmitter->SetSortOrigin( GetAbsOrigin() );

	if ( bExhaust )
	{
		m_flKartExhaustAccum += gpGlobals->frametime * KART_EXHAUST_RATE;
		int nCount = (int)m_flKartExhaustAccum;
		m_flKartExhaustAccum -= nCount;
		if ( nCount > 0 )
		{
			EmitKartExhaust( MIN( nCount, KART_FX_MAX_PER_THINK ) );
		}
	}

	if ( bSparks )
	{
		m_flKartSparkAccum += gpGlobals->frametime * ( KART_SPARK_RATE_BASE + KART_SPARK_RATE_TIER * GetKartDriftTier() );
		int nCount = (int)m_flKartSparkAccum;
		m_flKartSparkAccum -= nCount;
		if ( nCount > 0 )
		{
			EmitKartDriftSparks( MIN( nCount, KART_FX_MAX_PER_THINK ) );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Boost flame: a glow on the exhaust pipe and flame puffs blown out
//			of it. Models without an exhaust attachment use a point behind the
//			kart hull. The particles carry the kart's velocity so the flame
//			stays on the pipe at speed.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::EmitKartExhaust( int nCount )
{
	Vector vecForward, vecRight, vecUp;
	AngleVectors( QAngle( 0, m_flKartYaw, 0 ), &vecForward, &vecRight, &vecUp );

	Vector vecPos, vecDir;
	QAngle angExhaust;
	int iAttachment = LookupAttachment( "exhaust" );
	if ( iAttachment > 0 && GetAttachment( iAttachment, vecPos, angExhaust ) )
	{
		AngleVectors( angExhaust, &vecDir );
	}
	else
	{
		vecPos = GetAbsOrigin() + vecForward * ( KART_HULL_MIN.x - 4.0f ) + vecUp * 24.0f;
		vecDir = -vecForward;
	}

	Vector vecKartVel;
	EstimateAbsVelocity( vecKartVel );

	PMaterialHandle hGlow = m_pKartFXEmitter->GetPMaterial( "sprites/light_glow02_add" );
	PMaterialHandle hHalo = m_pKartFXEmitter->GetPMaterial( "effects/kart_glow" );

	for ( int i = 0; i < nCount; i++ )
	{
		// Hot core on the pipe.
		SimpleParticle *pParticle = m_pKartFXEmitter->AddSimpleParticle( hGlow, vecPos, 0.05f, 22 );
		if ( pParticle )
		{
			pParticle->m_vecVelocity = vecKartVel;
			pParticle->m_uchColor[0] = 255;
			pParticle->m_uchColor[1] = 230;
			pParticle->m_uchColor[2] = 180;
			pParticle->m_uchStartAlpha = 255;
			pParticle->m_uchEndAlpha = 0;
			pParticle->m_uchStartSize = RandomInt( 18, 24 );
			pParticle->m_uchEndSize = 12;
		}

		// Wider orange halo.
		pParticle = m_pKartFXEmitter->AddSimpleParticle( hHalo, vecPos + vecDir * 6.0f, 0.06f, 40 );
		if ( pParticle )
		{
			pParticle->m_vecVelocity = vecKartVel;
			pParticle->m_uchColor[0] = 255;
			pParticle->m_uchColor[1] = 140;
			pParticle->m_uchColor[2] = 50;
			pParticle->m_uchStartAlpha = 160;
			pParticle->m_uchEndAlpha = 0;
			pParticle->m_uchStartSize = RandomInt( 34, 44 );
			pParticle->m_uchEndSize = 24;
		}

		// Flame puff blown out of the pipe.
		char szFlame[32];
		Q_snprintf( szFlame, sizeof( szFlame ), "sprites/flamelet%d", RandomInt( 1, 5 ) );
		pParticle = m_pKartFXEmitter->AddSimpleParticle( m_pKartFXEmitter->GetPMaterial( szFlame ), vecPos, RandomFloat( 0.08f, 0.14f ), 12 );
		if ( pParticle )
		{
			pParticle->m_vecVelocity = vecKartVel + vecDir * RandomFloat( 180.0f, 280.0f ) + vecRight * RandomFloat( -25.0f, 25.0f ) + vecUp * RandomFloat( -10.0f, 30.0f );
			pParticle->m_uchColor[0] = 255;
			pParticle->m_uchColor[1] = 255;
			pParticle->m_uchColor[2] = 255;
			pParticle->m_uchStartAlpha = 255;
			pParticle->m_uchEndAlpha = 0;
			pParticle->m_uchStartSize = RandomInt( 10, 14 );
			pParticle->m_uchEndSize = RandomInt( 2, 4 );
			pParticle->m_flRoll = RandomFloat( 0.0f, 360.0f );
			pParticle->m_flRollDelta = RandomFloat( -4.0f, 4.0f );
		}
	}
}

// Slipstream wind streaks: how many per second, and the air's speed past the kart
// on top of the kart's own.
#define KART_DRAFT_STREAK_RATE	30.0f
#define KART_DRAFT_STREAK_SPEED	400.0f

//-----------------------------------------------------------------------------
// Purpose: Faint white streaks blowing back past the local kart while it has the
//			slipstream bonus. They start ahead of the kart, in an arch over it
//			and to its sides that keeps the road in the middle clear.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::UpdateKartDraftFX( void )
{
	if ( !IsLocalPlayer() || !kart_draft_fx.GetBool() || !IsInKart() || !IsAlive() || !HasKartDraftBonus() )
	{
		m_flKartDraftAccum = 0.0f;
		return;
	}

	if ( !m_pKartDraftEmitter )
	{
		m_pKartDraftEmitter = CTrailParticles::Create( "C_HL2MP_Player::KartDraftFX" );
		if ( !m_pKartDraftEmitter )
			return;

		// No gravity and no collision.
		m_pKartDraftEmitter->Setup( GetAbsOrigin(), NULL, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, bitsPARTICLE_TRAIL_FADE, true );
	}
	m_pKartDraftEmitter->SetSortOrigin( GetAbsOrigin() );

	m_flKartDraftAccum += gpGlobals->frametime * KART_DRAFT_STREAK_RATE;
	int nCount = (int)m_flKartDraftAccum;
	m_flKartDraftAccum -= nCount;
	nCount = MIN( nCount, KART_FX_MAX_PER_THINK );
	if ( nCount <= 0 )
		return;

	// Along the kart's travel, not its nose, so the wind blows right in a drift.
	Vector vecForward, vecRight, vecUp;
	AngleVectors( QAngle( 0, m_flKartYaw - m_flKartSlipAngle, 0 ), &vecForward, &vecRight, &vecUp );

	PMaterialHandle hStreak = m_pKartDraftEmitter->GetPMaterial( "effects/kart_glow" );

	for ( int i = 0; i < nCount; i++ )
	{
		float flSin, flCos;
		SinCos( DEG2RAD( RandomFloat( 0.0f, 180.0f ) ), &flSin, &flCos );
		const float flRadius = RandomFloat( 55.0f, 100.0f );
		Vector vecPos = GetAbsOrigin() + vecForward * RandomFloat( 80.0f, 200.0f )
			+ vecRight * ( flCos * flRadius ) + vecUp * ( 16.0f + flSin * flRadius );

		TrailParticle *pStreak = (TrailParticle *)m_pKartDraftEmitter->AddParticle( sizeof( TrailParticle ), hStreak, vecPos );
		if ( !pStreak )
			break;

		pStreak->m_vecVelocity = vecForward * -KART_DRAFT_STREAK_SPEED;
		pStreak->m_flLifetime = 0.0f;
		pStreak->m_flDieTime = RandomFloat( 0.25f, 0.4f );
		pStreak->m_flLength = RandomFloat( 0.15f, 0.3f );	// seconds of travel: 60 to 120 units
		pStreak->m_flWidth = RandomFloat( 1.5f, 3.0f );
		Color32Init( pStreak->m_color, 255, 255, 255, 70 );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Mini-turbo sparks thrown back off each rear wheel, with a glow on
//			the wheel, in the color of the drift tier the charge has reached.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::EmitKartDriftSparks( int nCount )
{
	int nTier = clamp( GetKartDriftTier(), 1, (int)ARRAYSIZE( s_KartSparkColors ) - 1 );
	const color24 &color = s_KartSparkColors[ nTier ];

	Vector vecForward, vecLeft, vecUp;
	AngleVectors( QAngle( 0, m_flKartYaw, 0 ), &vecForward, &vecLeft, &vecUp );
	vecLeft.Negate();

	Vector vecKartVel;
	EstimateAbsVelocity( vecKartVel );

	PMaterialHandle hSpark = m_pKartFXEmitter->GetPMaterial( "sprites/light_glow02_add" );
	PMaterialHandle hGlow = m_pKartFXEmitter->GetPMaterial( "effects/kart_glow" );

	static const char *s_pszWheels[] = { "wheel_rl", "wheel_rr" };
	for ( int iWheel = 0; iWheel < 2; iWheel++ )
	{
		float flSide = iWheel == 0 ? 1.0f : -1.0f;

		Vector vecWheel;
		QAngle angWheel;
		int iAttachment = LookupAttachment( s_pszWheels[iWheel] );
		if ( iAttachment <= 0 || !GetAttachment( iAttachment, vecWheel, angWheel ) )
		{
			vecWheel = GetAbsOrigin() + vecForward * ( KART_HULL_MIN.x * 0.75f ) + vecLeft * ( flSide * KART_HULL_MAX.y * 0.75f );
		}
		vecWheel += vecUp * 3.0f;

		// Glow on the wheel, bigger with the tier.
		SimpleParticle *pParticle = m_pKartFXEmitter->AddSimpleParticle( hGlow, vecWheel, 0.08f, 16 );
		if ( pParticle )
		{
			pParticle->m_vecVelocity = vecKartVel;
			pParticle->m_uchColor[0] = color.r;
			pParticle->m_uchColor[1] = color.g;
			pParticle->m_uchColor[2] = color.b;
			pParticle->m_uchStartAlpha = 200;
			pParticle->m_uchEndAlpha = 0;
			pParticle->m_uchStartSize = 10 + 5 * nTier;
			pParticle->m_uchEndSize = 6 + 3 * nTier;
		}

		for ( int i = 0; i < nCount; i++ )
		{
			pParticle = m_pKartFXEmitter->AddSimpleParticle( hSpark, vecWheel, RandomFloat( 0.15f, 0.3f ), 4 );
			if ( !pParticle )
				break;

			pParticle->m_vecVelocity = vecKartVel * 0.7f
				- vecForward * RandomFloat( 60.0f, 160.0f )
				+ vecLeft * ( flSide * RandomFloat( 0.0f, 80.0f ) )
				+ vecUp * RandomFloat( 40.0f, 140.0f );
			pParticle->m_uchColor[0] = color.r;
			pParticle->m_uchColor[1] = color.g;
			pParticle->m_uchColor[2] = color.b;
			pParticle->m_uchStartAlpha = 255;
			pParticle->m_uchEndAlpha = 0;
			pParticle->m_uchStartSize = RandomInt( 3, 5 );
			pParticle->m_uchEndSize = 1;
		}
	}
}

// Dust puffs per second from each rear wheel at kart_max_speed, and the speed
// (units per second) below which there are none.
#define KART_DUST_RATE			40.0f
#define KART_DUST_MIN_SPEED		60.0f

// Dust color of a surface, before the light at the kart. Much lighter than the
// ground, or the puffs disappear into its texture.
static color24 KartDustColor( const char *pszSurface )
{
	static const struct
	{
		const char	*pszSurface;
		color24		color;
	} s_Colors[] =
	{
		{ "grass",			{ 230, 222, 170 } },
		{ "mud",			{ 180, 148, 116 } },
		{ "sand",			{ 255, 232, 182 } },
		{ "antlionsand",	{ 255, 232, 182 } },
		{ "gravel",			{ 228, 224, 214 } },
	};
	for ( int i = 0; i < ARRAYSIZE( s_Colors ); i++ )
	{
		if ( !Q_stricmp( pszSurface, s_Colors[i].pszSurface ) )
			return s_Colors[i].color;
	}

	color24 dirt = { 255, 218, 164 };
	return dirt;
}

//-----------------------------------------------------------------------------
// Purpose: Dust from the rear wheels of a kart driving on off-road ground, more
//			of it the faster it goes. Works from the kart's place and speed, so
//			remote karts get it too, and a boosting kart as well.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::UpdateKartOffroadFX( void )
{
	float flSpeed = fabs( m_flKartSpeed );
	if ( !kart_offroad_fx.GetBool() || !IsInKart() || !IsAlive() || IsDormant() || !( GetFlags() & FL_ONGROUND ) || flSpeed < KART_DUST_MIN_SPEED )
	{
		m_flKartDustAccum = 0.0f;
		return;
	}

	m_flKartDustAccum += gpGlobals->frametime * KART_DUST_RATE * MIN( flSpeed / MAX( kart_max_speed.GetFloat(), 1.0f ), 1.5f );
	int nCount = (int)m_flKartDustAccum;
	if ( nCount <= 0 )
		return;
	m_flKartDustAccum -= nCount;

	// Only traced when a puff is due.
	int nSurface = KartGroundSurface( GetAbsOrigin(), this );
	if ( !KartIsOffroadSurface( nSurface ) )
		return;

	EmitKartDust( MIN( nCount, KART_FX_MAX_PER_THINK ), KartDustColor( KartSurfaceName( nSurface ) ) );
}

//-----------------------------------------------------------------------------
// Purpose: nCount dust puffs at each rear wheel: they trail behind the kart,
//			rise, grow and fade out.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::EmitKartDust( int nCount, const color24 &color )
{
	if ( !m_pKartFXEmitter )
	{
		m_pKartFXEmitter = CSimpleEmitter::Create( "C_HL2MP_Player::KartBoostFX" );
		if ( !m_pKartFXEmitter )
			return;
	}
	m_pKartFXEmitter->SetSortOrigin( GetAbsOrigin() );

	Vector vecForward, vecRight, vecUp;
	AngleVectors( QAngle( 0, m_flKartYaw, 0 ), &vecForward, &vecRight, &vecUp );

	Vector vecKartVel;
	EstimateAbsVelocity( vecKartVel );

	// The puffs aren't lit, so they take the light here: no bright dust in the shade.
	// The light is linear and the color isn't, hence the gamma.
	Vector vecLight = WorldGetLightForPoint( GetAbsOrigin() + Vector( 0, 0, 16 ), true );
	float flRed = color.r * powf( clamp( vecLight.x, 0.01f, 1.0f ), 1.0f / 2.2f );
	float flGreen = color.g * powf( clamp( vecLight.y, 0.01f, 1.0f ), 1.0f / 2.2f );
	float flBlue = color.b * powf( clamp( vecLight.z, 0.01f, 1.0f ), 1.0f / 2.2f );

	PMaterialHandle hDust = m_pKartFXEmitter->GetPMaterial( "particle/particle_smokegrenade" );

	static const char *s_pszWheels[] = { "wheel_rl", "wheel_rr" };
	for ( int iWheel = 0; iWheel < 2; iWheel++ )
	{
		float flSide = iWheel == 0 ? -1.0f : 1.0f;	// along vecRight

		Vector vecWheel;
		QAngle angWheel;
		int iAttachment = LookupAttachment( s_pszWheels[iWheel] );
		if ( iAttachment <= 0 || !GetAttachment( iAttachment, vecWheel, angWheel ) )
		{
			vecWheel = GetAbsOrigin() + vecForward * ( KART_HULL_MIN.x * 0.75f ) + vecRight * ( flSide * KART_HULL_MAX.y * 0.75f );
		}

		for ( int i = 0; i < nCount; i++ )
		{
			Vector vecPos = vecWheel + vecUp * 4.0f + vecRight * RandomFloat( -5.0f, 5.0f );
			SimpleParticle *pParticle = m_pKartFXEmitter->AddSimpleParticle( hDust, vecPos, RandomFloat( 0.5f, 0.9f ), 8 );
			if ( !pParticle )
				return;

			pParticle->m_vecVelocity = vecKartVel * RandomFloat( 0.1f, 0.25f )
				+ vecRight * ( flSide * RandomFloat( 0.0f, 30.0f ) )
				+ vecUp * RandomFloat( 15.0f, 45.0f );

			float flShade = RandomFloat( 0.85f, 1.1f );
			pParticle->m_uchColor[0] = (unsigned char)MIN( flRed * flShade, 255.0f );
			pParticle->m_uchColor[1] = (unsigned char)MIN( flGreen * flShade, 255.0f );
			pParticle->m_uchColor[2] = (unsigned char)MIN( flBlue * flShade, 255.0f );
			pParticle->m_uchStartAlpha = RandomInt( 170, 220 );
			pParticle->m_uchEndAlpha = 0;
			pParticle->m_uchStartSize = RandomInt( 6, 10 );
			pParticle->m_uchEndSize = RandomInt( 28, 44 );
			pParticle->m_flRoll = RandomFloat( 0.0f, 360.0f );
			pParticle->m_flRollDelta = RandomFloat( -1.5f, 1.5f );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int C_HL2MP_Player::DrawModel( int flags )
{
	if ( !m_bReadyToDraw )
		return 0;

	// The chase camera was pulled into the kart by a wall: don't draw it from
	// inside. Checked per draw rather than in ShouldDraw, which is cached in the
	// leaf system. Its shadows still render.
	if ( m_bKartCamTooClose && IsLocalPlayer() && !( flags & STUDIO_SHADOWDEPTHTEXTURE ) )
		return 0;

    return BaseClass::DrawModel(flags);
}

//-----------------------------------------------------------------------------
// Should this object receive shadows?
//-----------------------------------------------------------------------------
bool C_HL2MP_Player::ShouldReceiveProjectedTextures( int flags )
{
	Assert( flags & SHADOW_FLAGS_PROJECTED_TEXTURE_TYPE_MASK );

	if ( IsEffectActive( EF_NODRAW ) )
		 return false;

	if( flags & SHADOW_FLAGS_FLASHLIGHT )
	{
		return true;
	}

	return BaseClass::ShouldReceiveProjectedTextures( flags );
}

void C_HL2MP_Player::DoImpactEffect( trace_t &tr, int nDamageType )
{
	if ( GetActiveWeapon() )
	{
		GetActiveWeapon()->DoImpactEffect( tr, nDamageType );
		return;
	}

	BaseClass::DoImpactEffect( tr, nDamageType );
}

void C_HL2MP_Player::PreThink( void )
{
	QAngle vTempAngles = GetLocalAngles();

	if ( GetLocalPlayer() == this )
	{
		vTempAngles[PITCH] = EyeAngles()[PITCH];
	}
	else
	{
		vTempAngles[PITCH] = m_angEyeAngles[PITCH];
	}

	if ( vTempAngles[YAW] < 0.0f )
	{
		vTempAngles[YAW] += 360.0f;
	}

	SetLocalAngles( vTempAngles );

	BaseClass::PreThink();
}

const QAngle &C_HL2MP_Player::EyeAngles()
{
	if( IsLocalPlayer() )
	{
		return BaseClass::EyeAngles();
	}
	else
	{
		return m_angEyeAngles;
	}
}

//-----------------------------------------------------------------------------
// Charge battery fully, turn off all devices.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::SuitPower_Initialize( void )
{
	m_HL2Local.m_bitsActiveDevices = 0x00000000;
	m_HL2Local.m_flSuitPower = 100.0;
	m_HL2Local.m_flSuitPowerLoad = 0.0;
}


//-----------------------------------------------------------------------------
// Purpose: Interface to drain power from the suit's power supply.
// Input:	Amount of charge to remove (expressed as percentage of full charge)
// Output:	Returns TRUE if successful, FALSE if not enough power available.
//-----------------------------------------------------------------------------
bool C_HL2MP_Player::SuitPower_Drain( float flPower )
{
	// Suitpower cheat on?
	if ( sv_infinite_aux_power.GetBool() )
		return true;

	m_HL2Local.m_flSuitPower -= flPower;

	if ( m_HL2Local.m_flSuitPower < 0.01 )
	{
		// Power is depleted!
		// Clamp and fail
		m_HL2Local.m_flSuitPower = 0.0;
		return false;
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Interface to add power to the suit's power supply
// Input:	Amount of charge to add
//-----------------------------------------------------------------------------
void C_HL2MP_Player::SuitPower_Charge( float flPower )
{
	m_HL2Local.m_flSuitPower += flPower;

	if( m_HL2Local.m_flSuitPower > 100.0 )
	{
		// Full charge, clamp.
		m_HL2Local.m_flSuitPower = 100.0;
	}
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
bool C_HL2MP_Player::SuitPower_IsDeviceActive( const CSuitPowerDevice &device )
{
	return (m_HL2Local.m_bitsActiveDevices & device.GetDeviceID()) != 0;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
bool C_HL2MP_Player::SuitPower_AddDevice( const CSuitPowerDevice &device )
{
	// Make sure this device is NOT active!!
	if( m_HL2Local.m_bitsActiveDevices & device.GetDeviceID() )
		return false;

	if( !IsSuitEquipped() )
		return false;

	m_HL2Local.m_bitsActiveDevices |= device.GetDeviceID();
	m_HL2Local.m_flSuitPowerLoad += device.GetDeviceDrainRate();
	return true;
}


//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
bool C_HL2MP_Player::SuitPower_RemoveDevice( const CSuitPowerDevice &device )
{
	// Make sure this device is active!!
	if( ! (m_HL2Local.m_bitsActiveDevices & device.GetDeviceID()) )
		return false;

	if( !IsSuitEquipped() )
		return false;

	// Take a little bit of suit power when you disable a device. If the device is shutting off
	// because the battery is drained, no harm done, the battery charge cannot go below 0. 
	// This code in combination with the delay before the suit can start recharging are a defense
	// against exploits where the player could rapidly tap sprint and never run out of power.
	MsgPredTest2( "[Client %d] [A REMOVE] m_HL2Local.m_flSuitPower: %f\n", gpGlobals->tickcount, m_HL2Local.m_flSuitPower );
	SuitPower_Drain( device.GetDeviceDrainRate() * 0.1f );
	MsgPredTest2( "[Client %d] [B REMOVE] m_HL2Local.m_flSuitPower: %f\n", gpGlobals->tickcount, m_HL2Local.m_flSuitPower );

	m_HL2Local.m_bitsActiveDevices &= ~device.GetDeviceID();
	m_HL2Local.m_flSuitPowerLoad -= device.GetDeviceDrainRate();

	if( m_HL2Local.m_bitsActiveDevices == 0x00000000 )
	{
		// With this device turned off, we can set this timer which tells us when the
		// suit power system entered a no-load state.
		m_HL2Local.m_flTimeAllSuitDevicesOff = gpGlobals->curtime;
	}

	return true;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
#define SUITPOWER_BEGIN_RECHARGE_DELAY	0.5f
bool C_HL2MP_Player::SuitPower_ShouldRecharge( void )
{
	// Make sure all devices are off.
	if( m_HL2Local.m_bitsActiveDevices != 0x00000000 )
		return false;

	// Is the system fully charged?
	if( m_HL2Local.m_flSuitPower >= 100.0f )
		return false; 

	// Has the system been in a no-load state for long enough
	// to begin recharging?
	if( gpGlobals->curtime < m_HL2Local.m_flTimeAllSuitDevicesOff + SUITPOWER_BEGIN_RECHARGE_DELAY )
		return false;

	return true;
}

void C_HL2MP_Player::SuitPower_Update( void )
{
	if( SuitPower_ShouldRecharge() )
	{
		SuitPower_Charge( SUITPOWER_CHARGE_RATE * gpGlobals->frametime );
	}
	else if( m_HL2Local.m_bitsActiveDevices )
	{
		float flPowerLoad = m_HL2Local.m_flSuitPowerLoad;

		//Since stickysprint quickly shuts off sprint if it isn't being used, this isn't an issue.
		// misyl: no sticky sprint for hl2mp.
		//if ( !sv_stickysprint.GetBool() )
		{
			if( SuitPower_IsDeviceActive(SuitDeviceSprint) )
			{
				if( CloseEnough(fabs(GetAbsVelocity().x), 0.0f) && CloseEnough(fabs(GetAbsVelocity().y), 0.0f) )
				{
					if ( CloseEnough( m_HL2Local.m_flSuitPowerLoad, SuitDeviceSprint.GetDeviceDrainRate() ) )
					{
						flPowerLoad = 0.0f;
					}
					else
					{
						// If player's not moving, don't drain sprint juice.
						flPowerLoad -= SuitDeviceSprint.GetDeviceDrainRate();
					}
				}
			}
		}

		if( SuitPower_IsDeviceActive(SuitDeviceFlashlight) )
		{
			//float factor;

			//factor = 1.0f / m_flFlashlightPowerDrainScale;

			float factor = 1.0f;

			flPowerLoad -= ( SuitDeviceFlashlight.GetDeviceDrainRate() * (1.0f - factor) );
		}

		SuitPower_Drain( flPowerLoad * gpGlobals->frametime );

	}
	MsgPredTest2( "[Client %d] m_HL2Local.m_flSuitPower: %f m_fIsSprinting: %d\n", gpGlobals->tickcount, m_HL2Local.m_flSuitPower, m_fIsSprinting ? 1 : 0 );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void C_HL2MP_Player::AddEntity( void )
{
	BaseClass::AddEntity();

	QAngle vTempAngles = GetLocalAngles();
	vTempAngles[PITCH] = m_angEyeAngles[PITCH];

	SetLocalAngles( vTempAngles );
		
	if ( !IsInKart() )
	{
		m_PlayerAnimState.Update();
	}

	// Zero out model pitch, blending takes care of all of it.
	SetLocalAnglesDim( X_INDEX, 0 );

	if( this != C_BasePlayer::GetLocalPlayer() )
	{
		if ( IsEffectActive( EF_DIMLIGHT ) )
		{
			int iAttachment = LookupAttachment( "anim_attachment_RH" );

			if ( iAttachment < 0 )
				return;

			Vector vecOrigin;
			QAngle eyeAngles = m_angEyeAngles;
	
			GetAttachment( iAttachment, vecOrigin, eyeAngles );

			Vector vForward;
			AngleVectors( eyeAngles, &vForward );
				
			trace_t tr;
			UTIL_TraceLine( vecOrigin, vecOrigin + (vForward * 200), MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );

			if( !m_pFlashlightBeam )
			{
				BeamInfo_t beamInfo;
				beamInfo.m_nType = TE_BEAMPOINTS;
				beamInfo.m_vecStart = tr.startpos;
				beamInfo.m_vecEnd = tr.endpos;
				beamInfo.m_pszModelName = "sprites/glow01.vmt";
				beamInfo.m_pszHaloName = "sprites/glow01.vmt";
				beamInfo.m_flHaloScale = 3.0;
				beamInfo.m_flWidth = 8.0f;
				beamInfo.m_flEndWidth = 35.0f;
				beamInfo.m_flFadeLength = 300.0f;
				beamInfo.m_flAmplitude = 0;
				beamInfo.m_flBrightness = 60.0;
				beamInfo.m_flSpeed = 0.0f;
				beamInfo.m_nStartFrame = 0.0;
				beamInfo.m_flFrameRate = 0.0;
				beamInfo.m_flRed = 255.0;
				beamInfo.m_flGreen = 255.0;
				beamInfo.m_flBlue = 255.0;
				beamInfo.m_nSegments = 8;
				beamInfo.m_bRenderable = true;
				beamInfo.m_flLife = 0.5;
				beamInfo.m_nFlags = FBEAM_FOREVER | FBEAM_ONLYNOISEONCE | FBEAM_NOTILE | FBEAM_HALOBEAM;
				
				m_pFlashlightBeam = beams->CreateBeamPoints( beamInfo );
			}

			if( m_pFlashlightBeam )
			{
				BeamInfo_t beamInfo;
				beamInfo.m_vecStart = tr.startpos;
				beamInfo.m_vecEnd = tr.endpos;
				beamInfo.m_flRed = 255.0;
				beamInfo.m_flGreen = 255.0;
				beamInfo.m_flBlue = 255.0;

				beams->UpdateBeamInfo( m_pFlashlightBeam, beamInfo );

				dlight_t *el = effects->CL_AllocDlight( 0 );
				el->origin = tr.endpos;
				el->radius = 50; 
				el->color.r = 200;
				el->color.g = 200;
				el->color.b = 200;
				el->die = gpGlobals->curtime + 0.1;
			}
		}
		else if ( m_pFlashlightBeam )
		{
			ReleaseFlashlight();
		}
	}
}

ShadowType_t C_HL2MP_Player::ShadowCastType( void ) 
{
	if ( !IsVisible() )
		 return SHADOWS_NONE;

	return SHADOWS_RENDER_TO_TEXTURE_DYNAMIC;
}


const QAngle& C_HL2MP_Player::GetRenderAngles()
{
	if ( IsRagdoll() )
	{
		return vec3_angle;
	}
	else if ( IsInKart() )
	{
		// The kart body faces its own heading, not the eyes. The local player's is
		// predicted; for everyone else the server's angles are all we have.
		float flYaw = IsLocalPlayer() ? m_flKartYaw : GetAbsAngles()[YAW];

		// A spin-out turns the body only, never the heading or the camera.
		flYaw += GetKartHitSpinYaw();

		// The karts built for this mod face +X; HL2's jeep faces -Y and would
		// drive sideways.
		const model_t *pModel = GetModel();
		if ( pModel && !V_stricmp( modelinfo->GetModelName( pModel ), KART_PLACEHOLDER_MODEL ) )
		{
			flYaw += KART_PLACEHOLDER_YAW;
		}

		m_angKartRenderAngles.Init( 0.0f, flYaw, 0.0f );

		// Pitch and roll with the ground: the heading's frame turned so its up is
		// the (smoothed) ground normal. Called several times a frame; only time
		// passing moves the smoothing.
		float flRate = kart_tilt_smooth.GetFloat();
		if ( flRate > 0.0f )
		{
			float flDelta = gpGlobals->curtime - m_flKartTiltTime;
			m_flKartTiltTime = gpGlobals->curtime;
			if ( flDelta < 0.0f || flDelta > 0.5f )
			{
				m_vecKartTiltNormal = m_vecKartGroundNormal;	// first frame, teleport or a long pause
			}
			else if ( flDelta > 0.0f )
			{
				m_vecKartTiltNormal = Lerp( 1.0f - expf( -flRate * flDelta ), m_vecKartTiltNormal, m_vecKartGroundNormal );
			}

			Vector vecUp = m_vecKartTiltNormal;
			if ( VectorNormalize( vecUp ) > 0.3f && vecUp.z > 0.3f )
			{
				Vector vecForward;
				AngleVectors( m_angKartRenderAngles, &vecForward );
				vecForward -= DotProduct( vecForward, vecUp ) * vecUp;
				VectorNormalize( vecForward );
				VectorAngles( vecForward, vecUp, m_angKartRenderAngles );
			}
		}

		return m_angKartRenderAngles;
	}
	else
	{
		return m_PlayerAnimState.GetRenderAngles();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Where the kart is drawn. The collision hull is a level box that stands
//			on a slope with one edge, so the kart's middle would hang above the
//			road (18 units on a 30 degree ramp): draw it that much lower, but never
//			below the road under its middle.
//-----------------------------------------------------------------------------
const Vector& C_HL2MP_Player::GetRenderOrigin()
{
	const Vector &vecUp = m_vecKartTiltNormal;
	if ( IsRagdoll() || !IsInKart() || kart_tilt_smooth.GetFloat() <= 0.0f || vecUp.z > 0.999f || vecUp.z < 0.3f )
		return BaseClass::GetRenderOrigin();

	// Asked for many times a frame: trace only when something moved.
	const Vector &vecOrigin = GetAbsOrigin();
	if ( vecOrigin != m_vecKartRenderBase || vecUp != m_vecKartRenderTilt )
	{
		m_vecKartRenderBase = vecOrigin;
		m_vecKartRenderTilt = vecUp;

		const float flDrop = KART_HULL_MAX.x * ( fabs( vecUp.x ) + fabs( vecUp.y ) ) / vecUp.z;
		trace_t tr;
		CTraceFilterNoNPCsOrPlayer filter( this, COLLISION_GROUP_PLAYER_MOVEMENT );	// karts can overlap
		UTIL_TraceLine( vecOrigin + Vector( 0.0f, 0.0f, 8.0f ), vecOrigin - Vector( 0.0f, 0.0f, flDrop ),
			MASK_PLAYERSOLID, &filter, &tr );

		m_vecKartRenderOrigin = vecOrigin;
		if ( !tr.startsolid )
		{
			m_vecKartRenderOrigin.z = MIN( tr.endpos.z, vecOrigin.z );
		}
	}

	return m_vecKartRenderOrigin;
}

bool C_HL2MP_Player::ShouldDraw( void )
{
	// If we're dead, our ragdoll will be drawn for us instead.
	if ( !IsAlive() )
		return false;

//	if( GetTeamNumber() == TEAM_SPECTATOR )
//		return false;

	if( IsLocalPlayer() && IsRagdoll() )
		return true;
	
	if ( IsRagdoll() )
		return false;

	return BaseClass::ShouldDraw();
}

void C_HL2MP_Player::NotifyShouldTransmit( ShouldTransmitState_t state )
{
	if ( state == SHOULDTRANSMIT_END )
	{
		if( m_pFlashlightBeam != NULL )
		{
			ReleaseFlashlight();
		}

		StopKartSounds();
		RemoveKartDriver();
		RemoveKartBuffer();
	}

	BaseClass::NotifyShouldTransmit( state );
}

void C_HL2MP_Player::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );

	if ( type == DATA_UPDATE_CREATED )
	{
		SetNextClientThink( CLIENT_THINK_ALWAYS );
	}

	UpdateVisibility();
}

void C_HL2MP_Player::PostDataUpdate( DataUpdateType_t updateType )
{
	if ( m_iSpawnInterpCounter != m_iSpawnInterpCounterCache )
	{
		MoveToLastReceivedPosition( true );
		ResetLatched();
		m_iSpawnInterpCounterCache = m_iSpawnInterpCounter;
	}

	BaseClass::PostDataUpdate( updateType );
}

void C_HL2MP_Player::ReleaseFlashlight( void )
{
	if( m_pFlashlightBeam )
	{
		m_pFlashlightBeam->flags = 0;
		m_pFlashlightBeam->die = gpGlobals->curtime - 1;

		m_pFlashlightBeam = NULL;
	}
}

float C_HL2MP_Player::GetFOV( void )
{
	//Find our FOV with offset zoom value
	float flFOVOffset = C_BasePlayer::GetFOV() + GetZoom();

	// Clamp FOV in MP
	int min_fov = GetMinFOV();
	
	// Don't let it go too low
	flFOVOffset = MAX( min_fov, flFOVOffset );

	return flFOVOffset;
}

//=========================================================
// Autoaim
// set crosshair position to point to enemey
//=========================================================
Vector C_HL2MP_Player::GetAutoaimVector( float flDelta )
{
	// Never autoaim a predicted weapon (for now)
	Vector	forward;
	AngleVectors( EyeAngles() + m_Local.m_vecPunchAngle, &forward );
	return	forward;
}

//-----------------------------------------------------------------------------
// Purpose: Returns whether or not we are allowed to sprint now.
//-----------------------------------------------------------------------------
bool C_HL2MP_Player::CanSprint( void )
{
	return ( (!m_Local.m_bDucked && !m_Local.m_bDucking) && (GetWaterLevel() != 3) );
}

extern ConVar sv_maxspeed;

void C_HL2MP_Player::HandleSpeedChanges( CMoveData *mv )
{
	int nChangedButtons = mv->m_nButtons ^ mv->m_nOldButtons;

	bool bJustPressedSpeed = !!( nChangedButtons & IN_SPEED );

	const bool bWantSprint = ( CanSprint() && IsSuitEquipped() && ( mv->m_nButtons & IN_SPEED ) );
	const bool bWantsToChangeSprinting = ( m_HL2Local.m_bNewSprinting != bWantSprint ) && ( nChangedButtons & IN_SPEED ) != 0;

	bool bSprinting = m_HL2Local.m_bNewSprinting;
	if ( bWantsToChangeSprinting )
	{
		if ( bWantSprint )
		{
			if ( m_HL2Local.m_flSuitPower < 10.0f )
			{
				if ( bJustPressedSpeed )
				{
					CPASAttenuationFilter filter( this );
					filter.UsePredictionRules();
					EmitSound( filter, entindex(), "HL2Player.SprintNoPower" );
				}
			}
			else
			{
				bSprinting = true;
			}
		}
		else
		{
			bSprinting = false;
		}
	}

	if ( m_HL2Local.m_flSuitPower < 0.01 )
	{
		bSprinting = false;
	}

	bool bWantWalking;

	if ( IsSuitEquipped() )
	{
		bWantWalking = ( mv->m_nButtons & IN_WALK ) && !bSprinting && !( mv->m_nButtons & IN_DUCK );
	}
	else
	{
		bWantWalking = true;
	}

	if ( bWantWalking )
	{
		bSprinting = false;
	}

	m_HL2Local.m_bNewSprinting = bSprinting;

	if ( bSprinting )
	{
		if ( bJustPressedSpeed )
		{
			CPASAttenuationFilter filter( this );
			filter.UsePredictionRules();
			EmitSound( filter, entindex(), "HL2Player.SprintStart" );
		}
		mv->m_flClientMaxSpeed = HL2_SPRINT_SPEED;
	}
	else if ( bWantWalking )
	{
		mv->m_flClientMaxSpeed = HL2_WALK_SPEED;
	}
	else
	{
		mv->m_flClientMaxSpeed = HL2_NORM_SPEED;
	}

	mv->m_flMaxSpeed = sv_maxspeed.GetFloat();
}

void C_HL2MP_Player::ReduceTimers( CMoveData* mv )
{
	bool bSprinting = mv->m_flClientMaxSpeed == HL2_SPRINT_SPEED;

	if ( bSprinting )
	{
		SuitPower_AddDevice( SuitDeviceSprint );
	}
	else
	{
		SuitPower_RemoveDevice( SuitDeviceSprint );
	}

	SuitPower_Update();
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void C_HL2MP_Player::StartWalking( void )
{
	SetMaxSpeed( HL2_WALK_SPEED );
	m_fIsWalking = true;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void C_HL2MP_Player::StopWalking( void )
{
	SetMaxSpeed( HL2_NORM_SPEED );
	m_fIsWalking = false;
}

void C_HL2MP_Player::ItemPreFrame( void )
{
	if ( GetFlags() & FL_FROZEN )
		 return;

	// Disallow shooting while zooming
	if ( m_nButtons & IN_ZOOM )
	{
		//FIXME: Held weapons like the grenade get sad when this happens
		m_nButtons &= ~(IN_ATTACK|IN_ATTACK2);
	}

	BaseClass::ItemPreFrame();

}
	
void C_HL2MP_Player::ItemPostFrame( void )
{
	if ( GetFlags() & FL_FROZEN )
		 return;

	BaseClass::ItemPostFrame();
}

C_BaseAnimating *C_HL2MP_Player::BecomeRagdollOnClient()
{
	// Let the C_CSRagdoll entity do this.
	// m_builtRagdoll = true;
	return NULL;
}

void C_HL2MP_Player::CalcView( Vector &eyeOrigin, QAngle &eyeAngles, float &zNear, float &zFar, float &fov )
{
	if ( IsInKart() && IsAlive() && !IsObserver() )
	{
		BaseClass::CalcView( eyeOrigin, eyeAngles, zNear, zFar, fov );
		CalcKartView( eyeOrigin, eyeAngles, fov );

		// CalcKartView places the camera from scratch, which drops the shake the
		// base view added.
		if ( cl_kart_camera_effects.GetBool() && !prediction->InPrediction() )
		{
			vieweffects->ApplyShake( eyeOrigin, eyeAngles, 1.0f );
		}
		return;
	}

	m_bKartCamActive = false;
	m_bKartCamTooClose = false;

	if ( m_lifeState != LIFE_ALIVE && !IsObserver() )
	{
		Vector origin = EyePosition();			

		IRagdoll *pRagdoll = GetRepresentativeRagdoll();

		if ( pRagdoll )
		{
			origin = pRagdoll->GetRagdollOrigin();
			origin.z += VEC_DEAD_VIEWHEIGHT_SCALED( this ).z; // look over ragdoll, not through
		}

		BaseClass::CalcView( eyeOrigin, eyeAngles, zNear, zFar, fov );

		eyeOrigin = origin;
		
		Vector vForward; 
		AngleVectors( eyeAngles, &vForward );

		VectorNormalize( vForward );
		VectorMA( origin, -CHASE_CAM_DISTANCE_MAX, vForward, eyeOrigin );

		Vector WALL_MIN( -WALL_OFFSET, -WALL_OFFSET, -WALL_OFFSET );
		Vector WALL_MAX( WALL_OFFSET, WALL_OFFSET, WALL_OFFSET );

		trace_t trace; // clip against world
		C_BaseEntity::PushEnableAbsRecomputations( false ); // HACK don't recompute positions while doing RayTrace
		UTIL_TraceHull( origin, eyeOrigin, WALL_MIN, WALL_MAX, MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &trace );
		C_BaseEntity::PopEnableAbsRecomputations();

		if (trace.fraction < 1.0)
		{
			eyeOrigin = trace.endpos;
		}
		
		return;
	}

	BaseClass::CalcView( eyeOrigin, eyeAngles, zNear, zFar, fov );
}

//-----------------------------------------------------------------------------
// Purpose: Steps a critically damped spring by flDelta seconds towards a target that
//			moved steadily from flFrom to flTo over them. flRate is the stiffness:
//			the spring trails a steadily moving target by 1 / flRate seconds, less
//			the part of the target's speed passed in flLead (all of it: no trail).
//			This is the exact solution, not an integration step, so the motion is
//			the same at any frame rate and stable at any stiffness.
//-----------------------------------------------------------------------------
static void KartCamSpring( float &flPos, float &flVel, float flFrom, float flTo, float flLead, float flRate, float flDelta )
{
	if ( flDelta <= 0.0f )
		return;

	float flOmega = 2.0f * flRate;
	float flTargetVel = ( flTo - flFrom ) / flDelta;
	float flTrail = ( flTargetVel - flLead ) / flRate;

	float flOffset = flPos - ( flFrom - flTrail );
	float flOffsetVel = flVel - flTargetVel;
	float flTemp = flOffsetVel + flOmega * flOffset;
	float flDecay = expf( -flOmega * flDelta );

	flPos = flTo - flTrail + ( flOffset + flTemp * flDelta ) * flDecay;
	flVel = flTargetVel + ( flOffsetVel - flOmega * flTemp * flDelta ) * flDecay;
}

//-----------------------------------------------------------------------------
// Purpose: Puts +kart_lookback on C for players whose config still has HL2DM's
//			"impulse 50" there: from an older version of the mod, or from the
//			config_default.cfg of the base game that a first start runs. The
//			impulse does nothing in a kart. A C bound to anything else, or to
//			nothing, is left alone.
//-----------------------------------------------------------------------------
class CKartLookBackBind : public CAutoGameSystem
{
public:
	CKartLookBackBind() : CAutoGameSystem( "CKartLookBackBind" ) {}

	virtual void LevelInitPostEntity( void )
	{
		if ( engine->Key_LookupBindingExact( "+kart_lookback" ) || engine->Key_LookupBindingExact( "+lookback" ) )
			return;

		const char *pszBinding = engine->Key_BindingForKey( KEY_C );
		if ( pszBinding && !V_stricmp( pszBinding, "impulse 50" ) )
		{
			engine->ClientCmd_Unrestricted( "bind c +kart_lookback\n" );
		}
	}
};
static CKartLookBackBind s_KartLookBackBind;

// Seconds off the ground before the chase camera levels out: longer than a hop.
#define KART_CAM_AIR_HOLD	0.75f

// Speed into the ground at which a landing starts to dip the chase camera (more than
// a hop on the flat, see kart_hop_velocity) and at which the dip is all of
// kart_cam_land_dip, in u/s.
#define KART_CAM_DIP_MIN_SPEED	200.0f
#define KART_CAM_DIP_MAX_SPEED	600.0f
#define KART_CAM_DIP_RATE		6.0f	// stiffness of the dip's spring

#define KART_CAM_SPEED_RATE		4.0f	// stiffness of the spring on the speed the effects see

#define KART_BOOST_SHAKE_FREQ	30.0f
#define KART_BOOST_SHAKE_TIME	0.35f

//-----------------------------------------------------------------------------
// Purpose: Forward speed as a fraction of the kart's top speed: above 1 in a
//			boost, 0 in reverse.
//-----------------------------------------------------------------------------
float C_HL2MP_Player::GetKartSpeedFraction( void ) const
{
	return MAX( m_flKartSpeed, 0.0f ) / MAX( kart_max_speed.GetFloat() * GetKartTopSpeedScale(), 1.0f );
}

//-----------------------------------------------------------------------------
// Purpose: Speed the speed streaks are drawn for, as a fraction of top speed. 0
//			when the view isn't this kart's chase camera looking ahead.
//-----------------------------------------------------------------------------
float C_HL2MP_Player::GetKartStreakSpeed( void ) const
{
	if ( !m_bKartCamActive || m_bKartCamLookBack || !cl_kart_camera_effects.GetBool() )
		return 0.0f;

	return m_flKartCamSpeed;
}

//-----------------------------------------------------------------------------
// Purpose: Steps the chase camera's landing dip, boost shake and smoothed speed.
//			They are only drawn: nothing here feeds back into the movement.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::UpdateKartCamEffects( bool bOnGround, float flDelta )
{
	const bool bEffects = cl_kart_camera_effects.GetBool();

	// Smoothed, so a hit or a wall doesn't snap the field of view.
	float flSpeed = GetKartSpeedFraction();
	KartCamSpring( m_flKartCamSpeed, m_flKartCamSpeedVel, flSpeed, flSpeed, 0.0f, KART_CAM_SPEED_RATE, flDelta );

	// Landing: push the dip's spring down by how hard the kart hit the ground.
	if ( !bOnGround )
	{
		m_vecKartCamAirVel = GetAbsVelocity();
	}
	else if ( !m_vecKartCamAirVel.IsZero() )
	{
		float flImpact = -DotProduct( m_vecKartCamAirVel, m_vecKartGroundNormal );
		float flDip = kart_cam_land_dip.GetFloat() * RemapValClamped( flImpact, KART_CAM_DIP_MIN_SPEED, KART_CAM_DIP_MAX_SPEED, 0.0f, 1.0f );

		// The speed that takes KartCamSpring exactly flDip away from rest.
		m_flKartCamDipVel = MIN( m_flKartCamDipVel, -flDip * M_E * 2.0f * KART_CAM_DIP_RATE );
		m_vecKartCamAirVel.Init();
	}
	KartCamSpring( m_flKartCamDip, m_flKartCamDipVel, 0.0f, 0.0f, 0.0f, KART_CAM_DIP_RATE, flDelta );
	if ( !bEffects )
	{
		m_flKartCamDip = m_flKartCamDipVel = 0.0f;
	}

	// A boost moves its end time ahead, also when it adds to a running one. The time
	// between shakes keeps a prediction correction from shaking twice for one boost.
	if ( IsKartBoosting() && m_flKartBoostEndTime > m_flKartCamBoostEnd + 0.1f &&
		fabsf( gpGlobals->curtime - m_flKartCamShakeTime ) > KART_BOOST_SHAKE_TIME )
	{
		m_flKartCamShakeTime = gpGlobals->curtime;
		if ( bEffects && kart_boost_shake.GetFloat() > 0.0f )
		{
			ScreenShake_t shake;
			shake.command = SHAKE_START;
			shake.amplitude = kart_boost_shake.GetFloat();
			shake.frequency = KART_BOOST_SHAKE_FREQ;
			shake.duration = KART_BOOST_SHAKE_TIME;
			vieweffects->Shake( shake );
		}
	}
	m_flKartCamBoostEnd = m_flKartBoostEndTime;
}

//-----------------------------------------------------------------------------
// Purpose: Cuts the chase camera to its resting place behind the kart.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::ResetKartCam( const Vector &vecTarget, const Vector &vecSlope )
{
	m_flKartCamYaw = m_flKartCamLastYaw = m_flKartYaw;
	m_flKartCamYawVel = 0.0f;
	m_vecKartCamPos = m_vecKartCamLastTarget = vecTarget;
	m_vecKartCamVel = GetAbsVelocity();
	m_vecKartCamSlope = m_vecKartCamSlopeTarget = vecSlope;
	m_vecKartCamSlopeVel.Init();
	m_flKartCamAirTime = 0.0f;
	m_flKartCamDrift = 0.0f;
	m_flKartCamDriftVel = 0.0f;
	m_flKartCamReach = 1.0f;
	m_flKartCamReachVel = 0.0f;
	m_flKartCamBoost = 0.0f;
	m_flKartCamBoostEnd = m_flKartBoostEndTime;
	m_flKartCamSpeed = GetKartSpeedFraction();
	m_flKartCamSpeedVel = 0.0f;
	m_vecKartCamAirVel.Init();
	m_flKartCamDip = 0.0f;
	m_flKartCamDipVel = 0.0f;
	m_iKartCamSpawnCounter = m_iSpawnInterpCounter;
	m_bKartCamActive = true;
}

//-----------------------------------------------------------------------------
// Purpose: Chase camera behind and above the kart. It looks at a point above the
//			kart's origin (smoothed like the first-person eye, so prediction
//			corrections don't jerk it) from kart_cam_dist behind the kart's
//			heading. Critically damped springs smooth the heading, the look-at
//			point (its height most, so hops and kerbs don't shake the view), the
//			pitch along the slope under the kart and the look into a drift.
//			+kart_lookback flips the view with no lag while held. A hull trace from
//			the kart keeps the camera out of walls: it slides in at once and eases
//			back out. A respawn or teleport cuts to the new place.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::CalcKartView( Vector &eyeOrigin, QAngle &eyeAngles, float &fov )
{
	float flDelta = gpGlobals->frametime;

	Vector vecSmooth;
	GetPredictionErrorSmoothingVector( vecSmooth );
	Vector vecTarget = GetAbsOrigin() + Vector( 0.0f, 0.0f, kart_cam_target_height.GetFloat() ) + vecSmooth;

	// The ground's rise per unit travelled along world x and y. The ground normal
	// is straight up in the air.
	bool bOnGround = GetGroundEntity() != NULL;
	Vector vecSlope = vec3_origin;
	if ( bOnGround )
	{
		float flUp = MAX( m_vecKartGroundNormal.z, 0.3f );
		vecSlope.Init( -m_vecKartGroundNormal.x / flUp, -m_vecKartGroundNormal.y / flUp, 0.0f );
	}

	// Respawned, or moved further than any kart can drive or fall in a frame.
	bool bTeleported = m_iKartCamSpawnCounter != m_iSpawnInterpCounter ||
		( vecTarget - m_vecKartCamLastTarget ).Length() > 64.0f + 4000.0f * flDelta;

	if ( !m_bKartCamActive || bTeleported )
	{
		ResetKartCam( vecTarget, vecSlope );
	}
	else if ( flDelta > 0.0f )
	{
		// Heading, unwrapped so the spring takes the short way round.
		float flYawTo = m_flKartCamYaw + AngleDiff( m_flKartYaw, m_flKartCamYaw );
		float flYawFrom = flYawTo - AngleDiff( m_flKartYaw, m_flKartCamLastYaw );
		KartCamSpring( m_flKartCamYaw, m_flKartCamYawVel, flYawFrom, flYawTo, 0.0f, kart_cam_follow.GetFloat(), flDelta );
		m_flKartCamYaw = AngleNormalize( m_flKartCamYaw );
		m_flKartCamLastYaw = m_flKartYaw;

		// Slope: keep the last one through a hop, level out in a longer flight.
		m_flKartCamAirTime = bOnGround ? 0.0f : m_flKartCamAirTime + flDelta;
		if ( bOnGround || m_flKartCamAirTime > KART_CAM_AIR_HOLD )
		{
			m_vecKartCamSlopeTarget = vecSlope;
		}

		for ( int i = 0; i < 2; i++ )
		{
			KartCamSpring( m_vecKartCamSlope[i], m_vecKartCamSlopeVel[i], m_vecKartCamSlopeTarget[i], m_vecKartCamSlopeTarget[i],
				0.0f, kart_cam_slope_follow.GetFloat(), flDelta );
		}

		// Look-at point. Along the ground it keeps up with a steady speed and only
		// absorbs changes. Its height trails, except for the climb of the slope.
		Vector vecTargetVel = ( vecTarget - m_vecKartCamLastTarget ) / flDelta;
		for ( int i = 0; i < 2; i++ )
		{
			KartCamSpring( m_vecKartCamPos[i], m_vecKartCamVel[i], m_vecKartCamLastTarget[i], vecTarget[i],
				vecTargetVel[i], kart_cam_pos_follow.GetFloat(), flDelta );
		}

		float flClimb = bOnGround ? vecTargetVel.x * m_vecKartCamSlope.x + vecTargetVel.y * m_vecKartCamSlope.y : 0.0f;
		KartCamSpring( m_vecKartCamPos.z, m_vecKartCamVel.z, m_vecKartCamLastTarget.z, vecTarget.z,
			flClimb, kart_cam_vert_follow.GetFloat(), flDelta );

		float flMaxTrail = kart_cam_vert_max.GetFloat();
		float flHeight = clamp( m_vecKartCamPos.z, vecTarget.z - flMaxTrail, vecTarget.z + flMaxTrail );
		if ( flHeight != m_vecKartCamPos.z )
		{
			// At the limit the camera moves with the kart.
			m_vecKartCamPos.z = flHeight;
			m_vecKartCamVel.z = vecTargetVel.z;
		}
		m_vecKartCamLastTarget = vecTarget;

		float flDrift = m_nKartDriftDir;
		KartCamSpring( m_flKartCamDrift, m_flKartCamDriftVel, flDrift, flDrift, 0.0f, kart_cam_drift_follow.GetFloat(), flDelta );

		UpdateKartCamEffects( bOnGround, flDelta );
	}

	// Everything keeps tracking while looking back, so letting go cuts straight
	// back to where the camera would be.
	bool bLookBack = ( input->GetButtonBits( 0 ) & IN_LOOKBACK ) != 0;
	float flCamYaw = bLookBack ? AngleNormalize( m_flKartCamYaw + 180.0f ) : m_flKartCamYaw;

	// Boost: ease the FOV kick and the pull-back in and out over kart_boost_cam_blend.
	const bool bEffects = cl_kart_camera_effects.GetBool();
	float flBoostTarget = bEffects && IsKartBoosting() ? 1.0f : 0.0f;
	float flBlendTime = bEffects ? kart_boost_cam_blend.GetFloat() : 0.0f;
	m_flKartCamBoost = flBlendTime > 0.0f ? Approach( flBoostTarget, m_flKartCamBoost, flDelta / flBlendTime ) : flBoostTarget;
	float flBoost = SimpleSpline( m_flKartCamBoost );

	// Behind and above the look-at point, tilted with the slope along the view.
	Vector vecForward, vecUp;
	AngleVectors( QAngle( 0.0f, flCamYaw, 0.0f ), &vecForward );
	float flPitch = -RAD2DEG( atanf( DotProduct( m_vecKartCamSlope, vecForward ) ) ) * kart_cam_slope.GetFloat();
	AngleVectors( QAngle( flPitch, flCamYaw, 0.0f ), &vecForward, NULL, &vecUp );
	float flCamDist = kart_cam_dist.GetFloat() + flBoost * kart_boost_cam_pullback.GetFloat();
	Vector vecLookAt = m_vecKartCamPos + Vector( 0.0f, 0.0f, m_flKartCamDip );
	Vector vecCamera = vecLookAt - vecForward * flCamDist + vecUp * kart_cam_height.GetFloat();

	Vector WALL_MIN( -WALL_OFFSET, -WALL_OFFSET, -WALL_OFFSET );
	Vector WALL_MAX( WALL_OFFSET, WALL_OFFSET, WALL_OFFSET );

	// Clip against the world from the kart itself: the smoothed point may be in the ground.
	trace_t trace;
	C_BaseEntity::PushEnableAbsRecomputations( false ); // HACK don't recompute positions while doing RayTrace
	UTIL_TraceHull( vecTarget, vecCamera, WALL_MIN, WALL_MAX, MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &trace );
	C_BaseEntity::PopEnableAbsRecomputations();

	// In at once, back out on a spring; a cut or a flip of the view starts afresh.
	float flReach = trace.startsolid ? 0.0f : trace.fraction;
	bool bCut = bTeleported || bLookBack != m_bKartCamLookBack;
	m_bKartCamLookBack = bLookBack;
	if ( !bCut )
	{
		KartCamSpring( m_flKartCamReach, m_flKartCamReachVel, flReach, flReach, 0.0f, kart_cam_wall_ease.GetFloat(), flDelta );
	}
	if ( bCut || m_flKartCamReach >= flReach )
	{
		m_flKartCamReach = flReach;
		m_flKartCamReachVel = 0.0f;
	}

	eyeOrigin = vecTarget + ( vecCamera - vecTarget ) * m_flKartCamReach;
	m_bKartCamTooClose = ( eyeOrigin - vecTarget ).Length() < kart_cam_min_dist.GetFloat();

	// The direction doesn't depend on the reach, so a wall never turns the view.
	Vector vecLook = vecLookAt - vecCamera;
	if ( vecLook.IsZero() )
	{
		vecLook = vecForward;	// kart_cam_dist and kart_cam_height are both 0
	}
	VectorAngles( vecLook, eyeAngles );
	eyeAngles[ROLL] = 0.0f;

	// Look into the turn while drifting: + is right, which is a smaller yaw.
	if ( !bLookBack )
	{
		eyeAngles[YAW] = AngleNormalize( eyeAngles[YAW] - m_flKartCamDrift * kart_cam_drift_angle.GetFloat() );
	}

	fov = kart_cam_fov.GetFloat() + flBoost * kart_boost_fov_kick.GetFloat();
	if ( bEffects )
	{
		// Squared: most of the widening comes near top speed.
		float flSpeed = clamp( m_flKartCamSpeed, 0.0f, 1.0f );
		fov += flSpeed * flSpeed * kart_cam_speed_fov.GetFloat();
	}
}

IRagdoll* C_HL2MP_Player::GetRepresentativeRagdoll() const
{
	if ( m_hRagdoll.Get() )
	{
		C_HL2MPRagdoll *pRagdoll = (C_HL2MPRagdoll*)m_hRagdoll.Get();

		return pRagdoll->GetIRagdoll();
	}
	else
	{
		return NULL;
	}
}

//HL2MPRAGDOLL


IMPLEMENT_CLIENTCLASS_DT_NOBASE( C_HL2MPRagdoll, DT_HL2MPRagdoll, CHL2MPRagdoll )
	RecvPropVector( RECVINFO(m_vecRagdollOrigin) ),
	RecvPropEHandle( RECVINFO( m_hPlayer ) ),
	RecvPropInt( RECVINFO( m_nModelIndex ) ),
	RecvPropInt( RECVINFO(m_nForceBone) ),
	RecvPropVector( RECVINFO(m_vecForce) ),
	RecvPropVector( RECVINFO( m_vecRagdollVelocity ) )
END_RECV_TABLE()



C_HL2MPRagdoll::C_HL2MPRagdoll()
{

}

C_HL2MPRagdoll::~C_HL2MPRagdoll()
{
	PhysCleanupFrictionSounds( this );

	if ( m_hPlayer )
	{
		m_hPlayer->CreateModelInstance();
	}
}

void C_HL2MPRagdoll::Interp_Copy( C_BaseAnimatingOverlay *pSourceEntity )
{
	if ( !pSourceEntity )
		return;
	
	VarMapping_t *pSrc = pSourceEntity->GetVarMapping();
	VarMapping_t *pDest = GetVarMapping();
    	
	// Find all the VarMapEntry_t's that represent the same variable.
	for ( int i = 0; i < pDest->m_Entries.Count(); i++ )
	{
		VarMapEntry_t *pDestEntry = &pDest->m_Entries[i];
		const char *pszName = pDestEntry->watcher->GetDebugName();
		for ( int j=0; j < pSrc->m_Entries.Count(); j++ )
		{
			VarMapEntry_t *pSrcEntry = &pSrc->m_Entries[j];
			if ( !Q_strcmp( pSrcEntry->watcher->GetDebugName(), pszName ) )
			{
				pDestEntry->watcher->Copy( pSrcEntry->watcher );
				break;
			}
		}
	}
}

void C_HL2MPRagdoll::ImpactTrace( trace_t *pTrace, int iDamageType, const char *pCustomImpactName )
{
	IPhysicsObject *pPhysicsObject = VPhysicsGetObject();

	if( !pPhysicsObject )
		return;

	Vector dir = pTrace->endpos - pTrace->startpos;

	if ( iDamageType == DMG_BLAST )
	{
		dir *= 4000;  // adjust impact strenght
				
		// apply force at object mass center
		pPhysicsObject->ApplyForceCenter( dir );
	}
	else
	{
		Vector hitpos;  
	
		VectorMA( pTrace->startpos, pTrace->fraction, dir, hitpos );
		VectorNormalize( dir );

		dir *= 4000;  // adjust impact strenght

		// apply force where we hit it
		pPhysicsObject->ApplyForceOffset( dir, hitpos );	

		// Blood spray!
//		FX_CS_BloodSpray( hitpos, dir, 10 );
	}

	m_pRagdoll->ResetRagdollSleepAfterTime();
}


void C_HL2MPRagdoll::CreateHL2MPRagdoll( void )
{
	// First, initialize all our data. If we have the player's entity on our client,
	// then we can make ourselves start out exactly where the player is.
	C_HL2MP_Player *pPlayer = dynamic_cast< C_HL2MP_Player* >( m_hPlayer.Get() );
	
	if ( pPlayer && !pPlayer->IsDormant() )
	{
		// move my current model instance to the ragdoll's so decals are preserved.
		pPlayer->SnatchModelInstance( this );

		VarMapping_t *varMap = GetVarMapping();

		// Copy all the interpolated vars from the player entity.
		// The entity uses the interpolated history to get bone velocity.
		bool bRemotePlayer = (pPlayer != C_BasePlayer::GetLocalPlayer());			
		if ( bRemotePlayer )
		{
			Interp_Copy( pPlayer );

			SetAbsAngles( pPlayer->GetRenderAngles() );
			GetRotationInterpolator().Reset();

			m_flAnimTime = pPlayer->m_flAnimTime;
			SetSequence( pPlayer->GetSequence() );
			m_flPlaybackRate = pPlayer->GetPlaybackRate();
		}
		else
		{
			// This is the local player, so set them in a default
			// pose and slam their velocity, angles and origin
			SetAbsOrigin( m_vecRagdollOrigin );
			
			SetAbsAngles( pPlayer->GetRenderAngles() );

			SetAbsVelocity( m_vecRagdollVelocity );

			int iSeq = pPlayer->GetSequence();
			if ( iSeq == -1 )
			{
				Assert( false );	// missing walk_lower?
				iSeq = 0;
			}
			
			SetSequence( iSeq );	// walk_lower, basic pose
			SetCycle( 0.0 );

			Interp_Reset( varMap );
		}		
	}
	else
	{
		// overwrite network origin so later interpolation will
		// use this position
		SetNetworkOrigin( m_vecRagdollOrigin );

		SetAbsOrigin( m_vecRagdollOrigin );
		SetAbsVelocity( m_vecRagdollVelocity );

		Interp_Reset( GetVarMapping() );
		
	}

	SetModelIndex( m_nModelIndex );

	// Make us a ragdoll..
	m_nRenderFX = kRenderFxRagdoll;

	matrix3x4_t boneDelta0[MAXSTUDIOBONES];
	matrix3x4_t boneDelta1[MAXSTUDIOBONES];
	matrix3x4_t currentBones[MAXSTUDIOBONES];
	const float boneDt = 0.05f;

	if ( pPlayer && !pPlayer->IsDormant() )
	{
		pPlayer->GetRagdollInitBoneArrays( boneDelta0, boneDelta1, currentBones, boneDt );
	}
	else
	{
		GetRagdollInitBoneArrays( boneDelta0, boneDelta1, currentBones, boneDt );
	}

	InitAsClientRagdoll( boneDelta0, boneDelta1, currentBones, boneDt );
}


void C_HL2MPRagdoll::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );

	if ( type == DATA_UPDATE_CREATED )
	{
		CreateHL2MPRagdoll();
	}
}

IRagdoll* C_HL2MPRagdoll::GetIRagdoll() const
{
	return m_pRagdoll;
}

void C_HL2MPRagdoll::UpdateOnRemove( void )
{
	VPhysicsSetObject( NULL );

	BaseClass::UpdateOnRemove();
}

//-----------------------------------------------------------------------------
// Purpose: clear out any face/eye values stored in the material system
//-----------------------------------------------------------------------------
void C_HL2MPRagdoll::SetupWeights( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights )
{
	BaseClass::SetupWeights( pBoneToWorld, nFlexWeightCount, pFlexWeights, pFlexDelayedWeights );

	static float destweight[128];
	static bool bIsInited = false;

	CStudioHdr *hdr = GetModelPtr();
	if ( !hdr )
		return;

	int nFlexDescCount = hdr->numflexdesc();
	if ( nFlexDescCount )
	{
		Assert( !pFlexDelayedWeights );
		memset( pFlexWeights, 0, nFlexWeightCount * sizeof(float) );
	}

	if ( m_iEyeAttachment > 0 )
	{
		matrix3x4_t attToWorld;
		if (GetAttachment( m_iEyeAttachment, attToWorld ))
		{
			Vector local, tmp;
			local.Init( 1000.0f, 0.0f, 0.0f );
			VectorTransform( local, attToWorld, tmp );
			modelrender->SetViewTarget( GetModelPtr(), GetBody(), tmp );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: The gamepad's triggers as a throttle, from -1 (left, brake) to 1
//			(right), and the IN_FORWARD and IN_BACK they hold down.
//
//			The input system puts both triggers on the Z axis with the same sign,
//			and the last one to move wins: only their button states tell which it
//			is, and letting go of one zeroes the axis under the other. So each
//			trigger keeps the last value that was surely its own. Both held cancel
//			out, like W and S.
//-----------------------------------------------------------------------------
static float KartTriggerThrottle( int &nButtons )
{
	static ConVarRef joy_axisbutton_threshold( "joy_axisbutton_threshold" );	// travel a trigger's button takes
	static bool s_bHeld[2];
	static float s_flValue[2];

	const ButtonCode_t nCodes[2] = { KEY_XBUTTON_LTRIGGER, KEY_XBUTTON_RTRIGGER };
	const float flAxis = MIN( abs( inputsystem->GetAnalogValue( (AnalogCode_t)JOYSTICK_AXIS( 0, JOY_AXIS_Z ) ) ) / ( MAX_BUTTONSAMPLE - 1.0f ), 1.0f );
	const bool bHeld[2] = { inputsystem->IsButtonDown( nCodes[0] ), inputsystem->IsButtonDown( nCodes[1] ) };
	const float flThreshold = joy_axisbutton_threshold.IsValid() ? joy_axisbutton_threshold.GetFloat() : 0.0f;

	for ( int i = 0; i < 2; i++ )
	{
		if ( bHeld[i] && !s_bHeld[i] )
		{
			s_flValue[i] = 1.0f;	// until the axis is known to be its own
		}
		if ( bHeld[i] && !bHeld[1 - i] && flAxis > 0.0f && flAxis >= flThreshold )
		{
			s_flValue[i] = flAxis;
		}
		s_bHeld[i] = bHeld[i];
	}

	nButtons = ( bHeld[0] ? IN_BACK : 0 ) | ( bHeld[1] ? IN_FORWARD : 0 );
	if ( bHeld[0] == bHeld[1] )
		return 0.0f;

	return bHeld[1] ? s_flValue[1] : -s_flValue[0];
}

//-----------------------------------------------------------------------------
// Purpose: Makes the command's forwardmove and sidemove the kart's throttle and
//			steering, KART_FULL_MOVE being full, for the client's prediction and
//			the server alike (KartInputAxis).
//
//			An axis with a key held is always full: the engine sends half a move
//			for the tick a key goes down in, which would soften the keyboard.
//			Sticks and triggers keep their analog value.
//-----------------------------------------------------------------------------
void C_HL2MP_Player::KartReadMoveInput( CUserCmd *pCmd )
{
	extern ConVar in_joystick;
	const bool bGamepad = in_joystick.GetBool();
	const int nKeys = input->GetButtonBits( 0 );	// held keys only: the command's IN_FORWARD and IN_BACK can come from the stick

	int nTriggers = 0;
	if ( bGamepad && kart_gamepad_triggers.GetBool() )
	{
		const float flTrigger = KartTriggerThrottle( nTriggers );
		if ( vgui::surface()->IsCursorVisible() )
		{
			nTriggers = 0;	// in a menu, as for the sticks
		}
		else
		{
			pCmd->forwardmove += flTrigger * KART_FULL_MOVE;
		}
	}

	if ( !bGamepad || ( nKeys & ( IN_FORWARD | IN_BACK ) ) )
	{
		pCmd->forwardmove = ( pCmd->forwardmove > 0.0f ) ? KART_FULL_MOVE : ( ( pCmd->forwardmove < 0.0f ) ? -KART_FULL_MOVE : 0.0f );
	}
	if ( !bGamepad || ( nKeys & ( IN_MOVELEFT | IN_MOVERIGHT ) ) )
	{
		pCmd->sidemove = ( pCmd->sidemove > 0.0f ) ? KART_FULL_MOVE : ( ( pCmd->sidemove < 0.0f ) ? -KART_FULL_MOVE : 0.0f );
	}

	if ( bGamepad )
	{
		// The buttons say gas or brake (engine sound, throwing an item backward):
		// not for a stick inside the dead zone.
		const float flThrottle = KartThrottleInput( pCmd->forwardmove );
		pCmd->buttons &= ~( IN_FORWARD | IN_BACK );
		pCmd->buttons |= ( nKeys & ( IN_FORWARD | IN_BACK ) ) | nTriggers;
		pCmd->buttons |= ( flThrottle > 0.0f ) ? IN_FORWARD : ( ( flThrottle < 0.0f ) ? IN_BACK : 0 );
	}

	m_flKartInputForward = pCmd->forwardmove;
	m_flKartInputSide = pCmd->sidemove;
}

//-----------------------------------------------------------------------------
// Purpose: Input handling. In kart mode the mouse does nothing and most keys
//			mean nothing: the view angle sent with every command is the kart's
//			predicted heading (so the engine's view angles, which in_main.cpp
//			sets from cmd->viewangles right after this, drop the mouse deltas),
//			and only the driving keys survive. forwardmove/sidemove are the
//			throttle and steering, see KartReadMoveInput.
//
//			Only a live, walking kart is locked: a dead kart spectates and a
//			noclipping one flies with the normal view, matching
//			CKartGameMovement::ShouldKartMove().
//-----------------------------------------------------------------------------
bool C_HL2MP_Player::CreateMove( float flInputSampleTime, CUserCmd *pCmd )
{
	bool bResult = BaseClass::CreateMove( flInputSampleTime, pCmd );

	if ( IsInKart() && IsAlive() && GetMoveType() == MOVETYPE_WALK )
	{
		KartReadMoveInput( pCmd );
		pCmd->buttons &= ( IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT | IN_JUMP | IN_ATTACK | IN_ATTACK2 | IN_SCORE | IN_LOOKBACK );
		pCmd->weaponselect = 0;
		pCmd->impulse = 0;
		pCmd->viewangles.Init( 0.0f, m_flKartYaw, 0.0f );
	}

	return bResult;
}

void C_HL2MP_Player::PostThink( void )
{
	BaseClass::PostThink();

	// Store the eye angles pitch so the client can compute its animation state correctly.
	m_angEyeAngles = EyeAngles();

	if ( GetFlags() & FL_DUCKING )
	{
		SetCollisionBounds( VEC_CROUCH_TRACE_MIN, VEC_CROUCH_TRACE_MAX );
	}
}