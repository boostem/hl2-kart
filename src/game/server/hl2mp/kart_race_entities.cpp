//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Kart race map entities. See kart_race_entities.h.
//
//=============================================================================//

#include "cbase.h"
#include "kart_race_entities.h"
#include "hl2mp_player.h"
#include "kart_shareddefs.h"
#include "hl2mp_gamerules.h"
#include "igamesystem.h"
#include "kart_items.h"
#include "GameEventListener.h"
#include "recipientfilter.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"

extern ISoundEmitterSystemBase *soundemitterbase;

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar kart_debug_server( "kart_debug_server", "0", 0, "1: draw kart race checkpoints, the finish line, grid slots, each kart model's attachments and the probes that keep karts out of walls with debug overlays, and log checkpoint and boost pad touches. 2: also draw the bots' racing line. The drawings only show on a listen server, for its host." );

ConVar kart_laps( "kart_laps", "0", FCVAR_NOTIFY, "Laps per race, overriding the kart_race_manager laps keyvalue. 0 uses the map's value.", true, 0, true, KART_MAX_LAPS );
ConVar kart_log_race( "kart_log_race", "0", 0, "1: print a line to the server console for every race start, lap, respawn and finish, in a fixed format for scripts (tools/test/soak_race.sh)." );
ConVar kart_wrongway_time( "kart_wrongway_time", "1", FCVAR_NOTIFY, "Seconds a kart has to face or drive against the track before it is told it is going the wrong way.", true, 0, false, 0 );

// Seconds a wrong-way kart has to face forward again before the warning clears.
#define KART_WRONGWAY_CLEAR_TIME	0.5f

// A kart facing more than ~100 degrees off the track is against it, one within
// ~80 degrees with it; in between the wrong-way state is kept (hysteresis).
#define KART_WRONGWAY_AGAINST_COS	-0.17f
#define KART_WRONGWAY_FORWARD_COS	0.17f

// Driving backwards along the track faster than this (u/s) counts as against it,
// whichever way the kart faces.
#define KART_WRONGWAY_BACKWARD_SPEED	100.0f

// How far below a checkpoint's center (beyond half its height) a respawn looks
// for the ground.
#define KART_RESPAWN_GROUND_DEPTH	128.0f

// How often the debug overlays are redrawn, in seconds.
#define KART_DEBUG_DRAW_INTERVAL	0.25f

static CKartRaceManager *g_pKartRaceManager = NULL;

CKartRaceManager *KartRaceManager( void )
{
	return g_pKartRaceManager;
}

//-----------------------------------------------------------------------------
// Map queries shared by the manager, spawn selection, validation and debug.
//-----------------------------------------------------------------------------
static int CheckpointSortFunc( CKartCheckpoint * const *a, CKartCheckpoint * const *b )
{
	if ( (*a)->GetIndex() != (*b)->GetIndex() )
		return (*a)->GetIndex() - (*b)->GetIndex();
	return (*a)->entindex() - (*b)->entindex();
}

static int StartSortFunc( CKartStart * const *a, CKartStart * const *b )
{
	if ( (*a)->GetGrid() != (*b)->GetGrid() )
		return (*a)->GetGrid() - (*b)->GetGrid();
	return (*a)->entindex() - (*b)->entindex();
}

// Every kart_finish and kart_checkpoint on the map, sorted by index.
static void GatherCheckpoints( CUtlVector< CKartCheckpoint * > &list )
{
	list.RemoveAll();

	static const char *s_pszClasses[] = { "kart_finish", "kart_checkpoint" };
	for ( int i = 0; i < ARRAYSIZE( s_pszClasses ); i++ )
	{
		CBaseEntity *pEnt = NULL;
		while ( ( pEnt = gEntList.FindEntityByClassname( pEnt, s_pszClasses[i] ) ) != NULL )
		{
			list.AddToTail( static_cast< CKartCheckpoint * >( pEnt ) );
		}
	}

	list.Sort( CheckpointSortFunc );
}

// Every kart_start on the map, sorted by grid slot.
static void GatherStarts( CUtlVector< CKartStart * > &list )
{
	list.RemoveAll();

	CBaseEntity *pEnt = NULL;
	while ( ( pEnt = gEntList.FindEntityByClassname( pEnt, "kart_start" ) ) != NULL )
	{
		list.AddToTail( static_cast< CKartStart * >( pEnt ) );
	}

	list.Sort( StartSortFunc );
}

// ##################################################################################
//	>> kart_checkpoint / kart_finish
// ##################################################################################
LINK_ENTITY_TO_CLASS( kart_checkpoint, CKartCheckpoint );
LINK_ENTITY_TO_CLASS( kart_finish, CKartFinish );

BEGIN_DATADESC( CKartCheckpoint )
	DEFINE_KEYFIELD( m_iIndex, FIELD_INTEGER, "index" ),
	DEFINE_KEYFIELD( m_iszRespawnTarget, FIELD_STRING, "respawn_target" ),
END_DATADESC()

CKartCheckpoint::CKartCheckpoint()
{
	m_iIndex = -1;
	m_iszRespawnTarget = NULL_STRING;
}

CBaseEntity *CKartCheckpoint::GetRespawnTarget( void )
{
	if ( !HasRespawnTargetName() )
		return NULL;

	return gEntList.FindEntityByName( NULL, m_iszRespawnTarget );
}

void CKartCheckpoint::Spawn( void )
{
	// Only players pass; StartTouch narrows that down to karts.
	AddSpawnFlags( SF_TRIGGER_ALLOW_CLIENTS );

	BaseClass::Spawn();

	InitTrigger();
}

void CKartCheckpoint::StartTouch( CBaseEntity *pOther )
{
	BaseClass::StartTouch( pOther );

	if ( !pOther->IsPlayer() || !PassesTriggerFilters( pOther ) )
		return;

	CHL2MP_Player *pPlayer = ToHL2MPPlayer( pOther );
	if ( !pPlayer || !pPlayer->IsInKart() || !pPlayer->IsAlive() )
		return;

	if ( KartRaceManager() )
	{
		KartRaceManager()->OnKartTouchedCheckpoint( pPlayer, m_iIndex );
	}
}

void CKartFinish::Spawn( void )
{
	m_iIndex = KART_FINISH_INDEX;

	BaseClass::Spawn();
}

// ##################################################################################
//	>> kart_respawn_zone
// ##################################################################################
LINK_ENTITY_TO_CLASS( kart_respawn_zone, CKartRespawnZone );

void CKartRespawnZone::Spawn( void )
{
	// Only players pass; StartTouch narrows that down to karts.
	AddSpawnFlags( SF_TRIGGER_ALLOW_CLIENTS );

	BaseClass::Spawn();

	InitTrigger();
}

void CKartRespawnZone::StartTouch( CBaseEntity *pOther )
{
	BaseClass::StartTouch( pOther );

	if ( !pOther->IsPlayer() || !PassesTriggerFilters( pOther ) )
		return;

	CHL2MP_Player *pPlayer = ToHL2MPPlayer( pOther );
	if ( pPlayer && pPlayer->IsInKart() )
	{
		pPlayer->KartRespawnAtCheckpoint( "zone" );
	}
}

// ##################################################################################
//	>> kart_start_lights
// ##################################################################################
#define KART_START_LIGHTS_MODEL	"models/kart/props/start_lights.mdl"

LINK_ENTITY_TO_CLASS( kart_start_lights, CKartStartLights );

void CKartStartLights::Precache( void )
{
	if ( GetModelName() == NULL_STRING )
	{
		SetModelName( AllocPooledString( KART_START_LIGHTS_MODEL ) );
	}

	PrecacheModel( STRING( GetModelName() ) );

	BaseClass::Precache();
}

void CKartStartLights::Spawn( void )
{
	Precache();

	// Solid to karts, like the other track props.
	SetSolid( SOLID_VPHYSICS );

	BaseClass::Spawn();
}

// ##################################################################################
//	>> kart_start
// ##################################################################################
LINK_ENTITY_TO_CLASS( kart_start, CKartStart );

BEGIN_DATADESC( CKartStart )
	DEFINE_KEYFIELD( m_iGrid, FIELD_INTEGER, "grid" ),
END_DATADESC()

CKartStart::CKartStart()
{
	m_iGrid = 0;
}

// True when no other live kart overlaps a kart hull standing on this slot.
static bool IsGridSlotFree( CKartStart *pStart, CHL2MP_Player *pPlayer )
{
	const Vector vecSize = KART_HULL_MAX - KART_HULL_MIN;
	const Vector &vecSpot = pStart->GetAbsOrigin();

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *pOther = UTIL_PlayerByIndex( i );
		if ( !pOther || pOther == pPlayer || !pOther->IsAlive() || pOther->IsObserver() )
			continue;

		Vector vecDelta = pOther->GetAbsOrigin() - vecSpot;
		if ( fabsf( vecDelta.x ) < vecSize.x && fabsf( vecDelta.y ) < vecSize.y && fabsf( vecDelta.z ) < vecSize.z )
			return false;
	}

	return true;
}

// While KartRace_RespawnOnGrid runs: player i takes slot i.
static CUtlVector< CHandle< CHL2MP_Player > > s_GridOrder;

CBaseEntity *KartRace_SelectGridSpawn( CHL2MP_Player *pPlayer )
{
	CUtlVector< CKartStart * > starts;
	GatherStarts( starts );

	int iAssigned = s_GridOrder.Find( pPlayer );
	if ( iAssigned >= 0 && iAssigned < starts.Count() )
		return starts[iAssigned];

	for ( int i = 0; i < starts.Count(); i++ )
	{
		// Slots handed out by KartRace_RespawnOnGrid stay theirs.
		if ( i < s_GridOrder.Count() )
			continue;

		if ( IsGridSlotFree( starts[i], pPlayer ) )
			return starts[i];
	}

	if ( starts.Count() )
	{
		Warning( "[kart] All %d kart_start slots are taken, spawning %s on a deathmatch spawn.\n", starts.Count(), pPlayer->GetPlayerName() );
	}

	return NULL;
}

void KartRace_RespawnOnGrid( const CUtlVector< CHL2MP_Player * > &order )
{
	s_GridOrder.RemoveAll();
	for ( int i = 0; i < order.Count(); i++ )
	{
		s_GridOrder.AddToTail( order[i] );
	}

	for ( int i = 0; i < order.Count(); i++ )
	{
		order[i]->ForceRespawn();
	}

	s_GridOrder.RemoveAll();
}

// ##################################################################################
//	>> kart_race_manager
// ##################################################################################
LINK_ENTITY_TO_CLASS( kart_race_manager, CKartRaceManager );

BEGIN_DATADESC( CKartRaceManager )
	DEFINE_KEYFIELD( m_iLaps, FIELD_INTEGER, "laps" ),
	DEFINE_KEYFIELD( m_iszTrackName, FIELD_STRING, "track_name" ),
	DEFINE_KEYFIELD( m_iszKillZ, FIELD_STRING, "kill_z" ),
	DEFINE_KEYFIELD( m_iszMusic, FIELD_STRING, "music" ),
	DEFINE_KEYFIELD( m_iszMusicFinal, FIELD_STRING, "music_final" ),

	DEFINE_THINKFUNC( RaceThink ),

	DEFINE_OUTPUT( m_OnRaceReset, "OnRaceReset" ),
	DEFINE_OUTPUT( m_OnCountdownStart, "OnCountdownStart" ),
	DEFINE_OUTPUT( m_OnRaceStart, "OnRaceStart" ),
	DEFINE_OUTPUT( m_OnLeaderLap, "OnLeaderLap" ),
	DEFINE_OUTPUT( m_OnFinalLap, "OnFinalLap" ),
	DEFINE_OUTPUT( m_OnFirstFinish, "OnFirstFinish" ),
	DEFINE_OUTPUT( m_OnRaceFinish, "OnRaceFinish" ),
	DEFINE_OUTPUT( m_OnRaceEnd, "OnRaceEnd" ),
END_DATADESC()

CKartRaceManager::CKartRaceManager()
{
	m_iLaps = 3;
	m_iszTrackName = NULL_STRING;
	m_iszKillZ = NULL_STRING;
	m_iszMusic = NULL_STRING;
	m_iszMusicFinal = NULL_STRING;
	m_bHasKillZ = false;
	m_flKillZ = 0.0f;
	m_bSomeoneFinished = false;
	m_nLeaderLap = 0;
}

CKartRaceManager::~CKartRaceManager()
{
	if ( g_pKartRaceManager == this )
	{
		g_pKartRaceManager = NULL;
	}
}

void CKartRaceManager::Spawn( void )
{
	BaseClass::Spawn();

	if ( g_pKartRaceManager && g_pKartRaceManager != this )
	{
		Warning( "[kart] More than one kart_race_manager on the map; removing the extra one ('%s').\n", GetDebugName() );
		UTIL_Remove( this );
		return;
	}

	g_pKartRaceManager = this;

	Precache();

	if ( kart_laps.GetInt() > 0 )
	{
		m_iLaps = kart_laps.GetInt();
	}

	if ( m_iLaps < 1 )
	{
		Warning( "[kart] kart_race_manager laps %d is invalid, using 1.\n", m_iLaps );
		m_iLaps = 1;
	}
	else if ( m_iLaps > KART_MAX_LAPS )
	{
		Warning( "[kart] kart_race_manager laps %d is more than %d, using %d.\n", m_iLaps, KART_MAX_LAPS, KART_MAX_LAPS );
		m_iLaps = KART_MAX_LAPS;
	}

	// Empty means no kill height: only kart_respawn_zone triggers respawn karts.
	m_bHasKillZ = ( m_iszKillZ != NULL_STRING && STRING( m_iszKillZ )[0] != '\0' );
	if ( m_bHasKillZ )
	{
		m_flKillZ = atof( STRING( m_iszKillZ ) );
	}

	if ( HL2MPRules() )
	{
		HL2MPRules()->SetKartLaps( m_iLaps );
	}

	SetupMusic();
}

//-----------------------------------------------------------------------------
// Purpose: Resolves a music keyvalue to its Kart.Music.* game sound and
//			precaches it. The value may name the entry itself or the track's
//			file: "music/hl2_song20_submix0.mp3" (with or without "sound/") is
//			"Kart.Music.hl2_song20_submix0". Empty, "none" and tracks without
//			an entry give an empty name.
//-----------------------------------------------------------------------------
static void KartRace_ResolveMusic( const char *pszKey, const char *pszMusic, char *pszSound, int nSoundSize )
{
	pszSound[0] = '\0';
	if ( pszMusic[0] == '\0' || !Q_stricmp( pszMusic, "none" ) )
		return;

	if ( !Q_strnicmp( pszMusic, KART_MUSIC_PREFIX, Q_strlen( KART_MUSIC_PREFIX ) ) )
	{
		Q_strncpy( pszSound, pszMusic, nSoundSize );
	}
	else
	{
		char szBase[MAX_PATH];
		Q_FileBase( pszMusic, szBase, sizeof( szBase ) );
		Q_snprintf( pszSound, nSoundSize, "%s%s", KART_MUSIC_PREFIX, szBase );
	}

	if ( !soundemitterbase->IsValidIndex( soundemitterbase->GetSoundIndex( pszSound ) ) )
	{
		Warning( "[kart] kart_race_manager %s '%s': no game sound '%s' in game_sounds_kart.txt, ignoring it.\n", pszKey, pszMusic, pszSound );
		pszSound[0] = '\0';
		return;
	}

	CBaseEntity::PrecacheScriptSound( pszSound );
}

//-----------------------------------------------------------------------------
// Purpose: Hands "music" and "music_final" to the game rules for the clients.
//			An empty "music" means the default track, "none" no music; without
//			a usable "music_final" the final lap keeps "music".
//-----------------------------------------------------------------------------
void CKartRaceManager::SetupMusic( void )
{
	const char *pszMusic = STRING( m_iszMusic );
	char szSound[KART_MUSIC_NAME_LENGTH];
	KartRace_ResolveMusic( "music", pszMusic[0] ? pszMusic : KART_MUSIC_DEFAULT, szSound, sizeof( szSound ) );

	char szFinal[KART_MUSIC_NAME_LENGTH];
	KartRace_ResolveMusic( "music_final", STRING( m_iszMusicFinal ), szFinal, sizeof( szFinal ) );

	if ( HL2MPRules() )
	{
		HL2MPRules()->SetKartMusic( szSound );
		HL2MPRules()->SetKartMusicFinal( szFinal );
	}
}

void CKartRaceManager::Precache( void )
{
	BaseClass::Precache();

	PrecacheScriptSound( KART_SOUND_CHECKPOINT );
	PrecacheScriptSound( KART_SOUND_LAP_COMPLETE );
	PrecacheScriptSound( KART_SOUND_MUSIC_FINISH );
}

void CKartRaceManager::Activate( void )
{
	BaseClass::Activate();

	if ( g_pKartRaceManager != this )
		return;

	// Every map entity has spawned by now (on map load and for ent_create alike).
	CollectCheckpoints();
	BuildRacingLine();
	KartRace_ValidateMap();

	SetThink( &CKartRaceManager::RaceThink );
	SetNextThink( gpGlobals->curtime );
}

void CKartRaceManager::CollectCheckpoints( void )
{
	CUtlVector< CKartCheckpoint * > list;
	GatherCheckpoints( list );

	m_Checkpoints.RemoveAll();
	for ( int i = 0; i < list.Count(); i++ )
	{
		m_Checkpoints.AddToTail( list[i] );
	}

	// The route: the line, then the first trigger of each checkpoint index.
	// Broken entries (see KartRace_ValidateMap) are left out.
	m_Route.RemoveAll();
	for ( int i = 0; i < list.Count(); i++ )
	{
		int index = list[i]->GetIndex();
		bool bFinish = FClassnameIs( list[i], "kart_finish" );

		if ( m_Route.Count() == 0 )
		{
			if ( !bFinish )
				continue;
		}
		else if ( bFinish || index <= m_Route.Tail().index || index > KART_MAX_CHECKPOINT_INDEX )
		{
			continue;
		}

		RoutePoint_t &point = m_Route[m_Route.AddToTail()];
		point.index = index;
		point.hTrigger = list[i];
		point.center = list[i]->WorldSpaceCenter();
		point.dir.Init();
		point.length = 0.0f;
	}

	// Without a checkpoint there is no lap to drive.
	if ( m_Route.Count() < 2 )
	{
		m_Route.RemoveAll();
		return;
	}

	for ( int i = 0; i < m_Route.Count(); i++ )
	{
		RoutePoint_t &point = m_Route[i];
		point.dir = m_Route[( i + 1 ) % m_Route.Count()].center - point.center;
		point.length = VectorNormalize( point.dir );
	}
}

void CKartRaceManager::BuildRacingLine( void )
{
	const Vector *pVecFinish = HasRoute() ? &m_Route[0].center : NULL;
	m_RacingLine.Build( pVecFinish );

	// The minimap draws the same line.
	if ( HL2MPRules() )
	{
		CUtlVector< Vector2D > outline;
		m_RacingLine.GetOutline( KART_MAP_MAX_TRACK_POINTS, outline );
		HL2MPRules()->SetKartTrack( outline, pVecFinish );
	}
}

CKartCheckpoint *CKartRaceManager::GetCheckpoint( int i ) const
{
	if ( i < 0 || i >= m_Checkpoints.Count() )
		return NULL;

	return m_Checkpoints[i].Get();
}

int CKartRaceManager::RoutePosition( int index ) const
{
	for ( int i = 0; i < m_Route.Count(); i++ )
	{
		if ( m_Route[i].index == index )
			return i;
	}

	return -1;
}

int CKartRaceManager::NextRouteIndex( int index ) const
{
	int p = RoutePosition( index );
	if ( p < 0 )
		return KART_FINISH_INDEX;

	return m_Route[( p + 1 ) % m_Route.Count()].index;
}

bool CKartRaceManager::SetKartRaceProgress( CHL2MP_Player *pPlayer, int nLap, int index )
{
	if ( !HasRoute() || RoutePosition( index ) < 0 || nLap < 0 )
		return false;

	if ( nLap == 0 )
	{
		// Before the first line crossing: the line is next.
		pPlayer->m_nKartLap = 0;
		pPlayer->m_nKartNextCheckpoint = KART_FINISH_INDEX;
		pPlayer->m_flKartLapStartTime = 0.0f;
		return true;
	}

	if ( pPlayer->m_nKartLap != nLap || pPlayer->m_flKartLapStartTime <= 0.0f )
	{
		pPlayer->m_flKartLapStartTime = gpGlobals->curtime;
	}
	pPlayer->m_nKartLap = nLap;
	pPlayer->m_nKartNextCheckpoint = NextRouteIndex( index );
	return true;
}

bool CKartRaceManager::IsRacing( CHL2MP_Player *pPlayer )
{
	return pPlayer && pPlayer->IsConnected() && pPlayer->IsInKart() && !pPlayer->IsHLTV()
		&& pPlayer->GetTeamNumber() != TEAM_SPECTATOR && !pPlayer->IsKartLateJoin();
}

static void KartRace_PlaySound( CHL2MP_Player *pPlayer, const char *pszSound )
{
	CSingleUserRecipientFilter filter( pPlayer );
	CBaseEntity::EmitSound( filter, pPlayer->entindex(), pszSound );
}

static void KartRace_FireCheckpointEvent( CHL2MP_Player *pPlayer, int index )
{
	IGameEvent *event = gameeventmanager->CreateEvent( KART_EVENT_CHECKPOINT );
	if ( event )
	{
		event->SetInt( "userid", pPlayer->GetUserID() );
		event->SetInt( "index", index );
		gameeventmanager->FireEvent( event );
	}
}

void CKartRaceManager::OnKartTouchedCheckpoint( CHL2MP_Player *pPlayer, int index )
{
	if ( kart_debug_server.GetBool() )
	{
		Msg( "[kart] %s touched checkpoint %d at %.2f (next %d)\n", pPlayer->GetPlayerName(), index, gpGlobals->curtime, pPlayer->m_nKartNextCheckpoint.Get() );
	}
	else
	{
		DevMsg( "[kart] %s touched checkpoint %d at %.2f (next %d)\n", pPlayer->GetPlayerName(), index, gpGlobals->curtime, pPlayer->m_nKartNextCheckpoint.Get() );
	}

	// Laps only count while the race flow runs a race: not while waiting for
	// karts, not during the countdown or at the results.
	if ( !HasRoute() || !IsRacing( pPlayer ) || pPlayer->m_bKartFinished || !HL2MPRules()->IsKartRaceRunning() )
		return;

	// Out of order (skipped, driven backwards or touched twice): nothing.
	if ( index != pPlayer->m_nKartNextCheckpoint )
		return;

	if ( index != KART_FINISH_INDEX )
	{
		pPlayer->m_nKartNextCheckpoint = NextRouteIndex( index );
		KartRace_FireCheckpointEvent( pPlayer, index );
		KartRace_PlaySound( pPlayer, KART_SOUND_CHECKPOINT );
		return;
	}

	// First time over the line: lap 1 starts.
	if ( pPlayer->m_nKartLap == 0 )
	{
		pPlayer->m_nKartLap = 1;
		pPlayer->m_flKartLapStartTime = gpGlobals->curtime;
		pPlayer->m_nKartNextCheckpoint = NextRouteIndex( KART_FINISH_INDEX );
		KartRace_FireCheckpointEvent( pPlayer, index );
		KartRace_PlaySound( pPlayer, KART_SOUND_CHECKPOINT );
		OnLapStarted( pPlayer );
		return;
	}

	// Over the line after every checkpoint: the lap is complete.
	float flLapTime = gpGlobals->curtime - pPlayer->m_flKartLapStartTime;
	pPlayer->m_flKartTotalTime += flLapTime;
	if ( pPlayer->m_flKartBestLap <= 0.0f || flLapTime < pPlayer->m_flKartBestLap )
	{
		pPlayer->m_flKartBestLap = flLapTime;
	}

	IGameEvent *event = gameeventmanager->CreateEvent( KART_EVENT_LAP );
	if ( event )
	{
		event->SetInt( "userid", pPlayer->GetUserID() );
		event->SetInt( "lap", pPlayer->m_nKartLap );
		event->SetFloat( "laptime", flLapTime );
		gameeventmanager->FireEvent( event );
	}

	KartRace_PlaySound( pPlayer, KART_SOUND_LAP_COMPLETE );

	DevMsg( "[kart] %s completed lap %d/%d in %.2f\n", pPlayer->GetPlayerName(), pPlayer->m_nKartLap.Get(), m_iLaps, flLapTime );
	if ( kart_log_race.GetBool() )
	{
		Msg( "[kart_log] lap \"%s\" %d/%d %.2f\n", pPlayer->GetPlayerName(), pPlayer->m_nKartLap.Get(), m_iLaps, flLapTime );
	}

	if ( pPlayer->m_nKartLap >= m_iLaps )
	{
		FinishRace( pPlayer, false );
		return;
	}

	pPlayer->m_nKartLap++;
	pPlayer->m_flKartLapStartTime = gpGlobals->curtime;
	pPlayer->m_nKartNextCheckpoint = NextRouteIndex( KART_FINISH_INDEX );
	OnLapStarted( pPlayer );
}

void CKartRaceManager::OnLapStarted( CHL2MP_Player *pPlayer )
{
	int nLap = pPlayer->m_nKartLap;
	if ( nLap <= m_nLeaderLap )
		return;

	m_nLeaderLap = nLap;
	m_OnLeaderLap.Set( nLap, pPlayer, this );

	if ( nLap == m_iLaps )
	{
		m_OnFinalLap.FireOutput( pPlayer, this );
	}
}

void CKartRaceManager::FinishRace( CHL2MP_Player *pPlayer, bool bDNF )
{
	// Finishers are ranked by when they crossed the line.
	int nPosition = 1;
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CHL2MP_Player *pOther = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		if ( pOther && pOther != pPlayer && IsRacing( pOther ) && pOther->m_bKartFinished )
		{
			nPosition++;
		}
	}

	pPlayer->m_bKartFinished = true;
	pPlayer->m_bKartDNF = bDNF;
	pPlayer->m_flKartFinishTime = gpGlobals->curtime;
	pPlayer->m_nKartRacePosition = nPosition;
	if ( !bDNF )
	{
		// A did-not-finish keeps its progress: it orders the karts finished together.
		pPlayer->m_flKartProgress = pPlayer->m_nKartLap + 1.0f;
	}

	IGameEvent *event = gameeventmanager->CreateEvent( KART_EVENT_RACE_FINISH );
	if ( event )
	{
		event->SetInt( "userid", pPlayer->GetUserID() );
		event->SetInt( "position", nPosition );
		event->SetFloat( "totaltime", pPlayer->m_flKartTotalTime );
		event->SetBool( "dnf", bDNF );
		gameeventmanager->FireEvent( event );
	}

	if ( kart_log_race.GetBool() )
	{
		Msg( "[kart_log] %s \"%s\" %d %.2f %.2f\n", bDNF ? "dnf" : "finish", pPlayer->GetPlayerName(), nPosition,
			pPlayer->m_flKartTotalTime.Get(), pPlayer->m_flKartBestLap.Get() );
	}

	if ( bDNF )
	{
		Msg( "[kart] %s did not finish, placed %d\n", pPlayer->GetPlayerName(), nPosition );
		return;
	}

	Msg( "[kart] %s finished %d in %.2f\n", pPlayer->GetPlayerName(), nPosition, pPlayer->m_flKartTotalTime.Get() );

	// Movement keeps working; the race flow starts the finish timeout.
	if ( !m_bSomeoneFinished )
	{
		m_bSomeoneFinished = true;
		m_OnFirstFinish.FireOutput( pPlayer, this );
		m_OnRaceFinish.FireOutput( pPlayer, this );
	}

	HL2MPRules()->OnKartFinished( pPlayer );
}

void CKartRaceManager::FireRaceReset( void )
{
	m_OnRaceReset.FireOutput( this, this );
}

void CKartRaceManager::FireCountdownStart( void )
{
	m_OnCountdownStart.FireOutput( this, this );
}

void CKartRaceManager::FireRaceEnd( void )
{
	m_OnRaceEnd.FireOutput( this, this );
}

void CKartRaceManager::StartRace( void )
{
	if ( kart_log_race.GetBool() )
	{
		int nKarts = 0;
		for ( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			if ( IsRacing( ToHL2MPPlayer( UTIL_PlayerByIndex( i ) ) ) )
			{
				nKarts++;
			}
		}
		Msg( "[kart_log] start %d laps %d karts\n", m_iLaps, nKarts );
	}

	m_OnRaceStart.FireOutput( this, this );
}

void CKartRaceManager::ResetRace( void )
{
	m_bSomeoneFinished = false;
	m_nLeaderLap = 0;

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CHL2MP_Player *pPlayer = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		if ( pPlayer )
		{
			pPlayer->ResetKartRaceState();
		}
	}

	RaceThink();
}

void CKartRaceManager::RaceThink( void )
{
	SetNextThink( gpGlobals->curtime );

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CHL2MP_Player *pPlayer = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		if ( IsRacing( pPlayer ) )
		{
			UpdateProgress( pPlayer );
		}
	}

	UpdatePositions();
	CheckKillZ();
}

//-----------------------------------------------------------------------------
// Purpose: The kart_log_race line for a kart put back on the track, and why:
//			"zone", "kill_z", "command" or "stuck" (a bot).
//-----------------------------------------------------------------------------
void KartRace_LogRespawn( CHL2MP_Player *pPlayer, const char *pszReason, const Vector &vecFrom )
{
	if ( !kart_log_race.GetBool() )
		return;

	Msg( "[kart_log] respawn \"%s\" %s lap %d next %d from %.0f %.0f %.0f\n", pPlayer->GetPlayerName(), pszReason,
		pPlayer->GetKartLap(), pPlayer->GetKartNextCheckpoint(), vecFrom.x, vecFrom.y, vecFrom.z );
}

//-----------------------------------------------------------------------------
// Purpose: Every kart that has fallen below kill_z goes back to its last
//			checkpoint. Late joiners and free drive too: anyone in a kart.
//-----------------------------------------------------------------------------
void CKartRaceManager::CheckKillZ( void )
{
	if ( !m_bHasKillZ )
		return;

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CHL2MP_Player *pPlayer = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		if ( !pPlayer || !pPlayer->IsInKart() || !pPlayer->IsAlive() || pPlayer->IsObserver() )
			continue;

		// Still frozen from a respawn: a respawn point below kill_z would loop.
		if ( pPlayer->m_flKartRespawnUnfreezeTime > 0.0f )
			continue;

		if ( pPlayer->GetAbsOrigin().z < m_flKillZ )
		{
			pPlayer->KartRespawnAtCheckpoint( "kill_z" );
		}
	}
}

bool CKartRaceManager::GetRespawnPoint( CHL2MP_Player *pPlayer, Vector &vecOrigin, QAngle &angFacing ) const
{
	if ( !HasRoute() )
		return false;

	// The last checkpoint hit is the one before the next. Before the first
	// crossing of the line that is the last checkpoint of the lap, behind the grid.
	const int nCount = m_Route.Count();
	int iNext = RoutePosition( pPlayer->m_nKartNextCheckpoint );
	if ( iNext < 0 )
	{
		iNext = 0;
	}
	const RoutePoint_t &last = m_Route[( iNext + nCount - 1 ) % nCount];
	CKartCheckpoint *pTrigger = last.hTrigger.Get();

	// A placed respawn point: its position and facing, as the mapper set them.
	CBaseEntity *pTarget = pTrigger ? pTrigger->GetRespawnTarget() : NULL;
	if ( pTarget )
	{
		vecOrigin = pTarget->GetAbsOrigin() + Vector( 0, 0, 1 );
		angFacing = QAngle( 0, pTarget->GetAbsAngles()[YAW], 0 );
		return true;
	}

	// Else on the ground under the trigger's center, raised 32 units when no
	// ground is found (or the center is inside something).
	Vector vecStart = last.center + Vector( 0, 0, 32 );
	float flDepth = KART_RESPAWN_GROUND_DEPTH + 32.0f;
	if ( pTrigger )
	{
		flDepth += pTrigger->CollisionProp()->OBBSize().z * 0.5f;
	}

	trace_t tr;
	UTIL_TraceHull( vecStart, vecStart - Vector( 0, 0, flDepth ), pPlayer->GetPlayerMins(), pPlayer->GetPlayerMaxs(),
		MASK_PLAYERSOLID, pPlayer, COLLISION_GROUP_PLAYER_MOVEMENT, &tr );
	vecOrigin = ( !tr.startsolid && tr.fraction < 1.0f ) ? tr.endpos + Vector( 0, 0, 1 ) : vecStart;

	angFacing = QAngle( 0, UTIL_VecToYaw( m_Route[iNext].center - vecOrigin ), 0 );
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: progress = lap + ( prev + t ) / count, where prev is the route
//			position of the last checkpoint hit and t how far the kart is
//			along the segment from it to the next one (its projection onto the
//			segment, clamped to 0..1). Straight segments make it monotonic
//			along the track; it only steps forward when a checkpoint is hit.
//-----------------------------------------------------------------------------
void CKartRaceManager::UpdateProgress( CHL2MP_Player *pPlayer )
{
	// Finishers keep the value FinishRace gave them; the dead keep their last.
	if ( !HasRoute() || pPlayer->m_bKartFinished || !pPlayer->IsAlive() )
	{
		pPlayer->m_bKartWrongWay = false;
		pPlayer->m_flKartWrongWayTime = 0.0f;
		return;
	}

	const int nCount = m_Route.Count();
	int iNext = RoutePosition( pPlayer->m_nKartNextCheckpoint );
	if ( iNext < 0 )
	{
		iNext = 0;
	}
	int iPrev = ( iNext + nCount - 1 ) % nCount;

	const RoutePoint_t &seg = m_Route[iPrev];
	float t = 1.0f;
	if ( seg.length > 1.0f )
	{
		t = clamp( DotProduct( pPlayer->WorldSpaceCenter() - seg.center, seg.dir ) / seg.length, 0.0f, 1.0f );
	}

	pPlayer->m_flKartProgress = pPlayer->m_nKartLap + ( iPrev + t ) / nCount;

	UpdateWrongWay( pPlayer, iPrev );
}

//-----------------------------------------------------------------------------
// Purpose: Wrong way: while the race runs, a kart facing against the segment
//			it is on (from the last checkpoint to the next) or driving
//			backwards along it for kart_wrongway_time is going the wrong way.
//			It clears once the kart has faced forward for
//			KART_WRONGWAY_CLEAR_TIME. Sideways in between keeps the state, so
//			it doesn't flicker in corners or against a wall.
//-----------------------------------------------------------------------------
void CKartRaceManager::UpdateWrongWay( CHL2MP_Player *pPlayer, int iSegment )
{
	if ( !HL2MPRules()->IsKartRaceRunning() || ( pPlayer->GetFlags() & FL_FROZEN ) )
	{
		pPlayer->m_bKartWrongWay = false;
		pPlayer->m_flKartWrongWayTime = 0.0f;
		return;
	}

	Vector2D vecTrack = m_Route[iSegment].dir.AsVector2D();
	if ( Vector2DNormalize( vecTrack ) < 0.01f )
		return;

	float flYaw = DEG2RAD( pPlayer->GetKartYaw() );
	float flFacing = DotProduct2D( Vector2D( cosf( flYaw ), sinf( flYaw ) ), vecTrack );
	float flTrackSpeed = DotProduct2D( pPlayer->GetAbsVelocity().AsVector2D(), vecTrack );

	bool bBackward = flTrackSpeed < -KART_WRONGWAY_BACKWARD_SPEED;
	bool bAgainst = bBackward || flFacing < KART_WRONGWAY_AGAINST_COS;
	bool bForward = !bBackward && flFacing > KART_WRONGWAY_FORWARD_COS;

	bool bFlip = pPlayer->m_bKartWrongWay ? bForward : bAgainst;
	if ( !bFlip )
	{
		pPlayer->m_flKartWrongWayTime = 0.0f;
		return;
	}

	pPlayer->m_flKartWrongWayTime += TICK_INTERVAL;
	float flNeeded = pPlayer->m_bKartWrongWay ? KART_WRONGWAY_CLEAR_TIME : kart_wrongway_time.GetFloat();
	if ( pPlayer->m_flKartWrongWayTime < flNeeded )
		return;

	pPlayer->m_bKartWrongWay = !pPlayer->m_bKartWrongWay;
	pPlayer->m_flKartWrongWayTime = 0.0f;

	if ( kart_debug_server.GetBool() )
	{
		Msg( "[kart] %s %s at %.2f\n", pPlayer->GetPlayerName(), pPlayer->m_bKartWrongWay ? "is going the wrong way" : "is going the right way again", gpGlobals->curtime );
	}
}

// Finishers first, by finish time, then everyone else by progress. Karts
// finished in the same tick (the did-not-finish ones) go by progress too.
static int RaceOrderSortFunc( CHL2MP_Player * const *a, CHL2MP_Player * const *b )
{
	const CHL2MP_Player *pA = *a;
	const CHL2MP_Player *pB = *b;

	if ( pA->IsKartFinished() != pB->IsKartFinished() )
		return pA->IsKartFinished() ? -1 : 1;

	if ( pA->IsKartFinished() && pA->GetKartFinishTime() != pB->GetKartFinishTime() )
		return pA->GetKartFinishTime() < pB->GetKartFinishTime() ? -1 : 1;

	if ( pA->GetKartProgress() != pB->GetKartProgress() )
		return pA->GetKartProgress() > pB->GetKartProgress() ? -1 : 1;

	return pA->entindex() - pB->entindex();
}

void CKartRaceManager::FinishStragglers( void )
{
	CUtlVectorFixed< CHL2MP_Player *, MAX_PLAYERS > stragglers;

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CHL2MP_Player *pPlayer = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		if ( IsRacing( pPlayer ) && !pPlayer->m_bKartFinished )
		{
			UpdateProgress( pPlayer );
			stragglers.AddToTail( pPlayer );
		}
	}

	stragglers.Sort( RaceOrderSortFunc );

	for ( int i = 0; i < stragglers.Count(); i++ )
	{
		FinishRace( stragglers[i], true );
	}

	UpdatePositions();
}

void CKartRaceManager::UpdatePositions( void )
{
	CUtlVectorFixed< CHL2MP_Player *, MAX_PLAYERS > racers;

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CHL2MP_Player *pPlayer = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		if ( !pPlayer )
			continue;

		if ( HasRoute() && IsRacing( pPlayer ) )
		{
			racers.AddToTail( pPlayer );
		}
		else
		{
			pPlayer->m_nKartRacePosition = 0;
		}
	}

	racers.Sort( RaceOrderSortFunc );

	for ( int i = 0; i < racers.Count(); i++ )
	{
		racers[i]->m_nKartRacePosition = i + 1;
	}

	if ( HL2MPRules() )
	{
		HL2MPRules()->SetKartRacers( racers.Count() );
	}
}

// ##################################################################################
//	>> Validation
// ##################################################################################
void KartRace_ValidateMap( void )
{
	CUtlVector< CKartCheckpoint * > checkpoints;
	CUtlVector< CKartStart * > starts;
	GatherCheckpoints( checkpoints );
	GatherStarts( starts );

	// No race entities at all: a free-drive map, nothing to say.
	if ( !KartRaceManager() && !checkpoints.Count() && !starts.Count() && !CKartRacingLine::CountMapNodes() )
		return;

	if ( !KartRaceManager() )
	{
		Warning( "[kart] Map has race entities but no kart_race_manager: no race will run.\n" );
	}

	int nFinish = 0;
	int iExpected = 1;
	for ( int i = 0; i < checkpoints.Count(); i++ )
	{
		int index = checkpoints[i]->GetIndex();
		if ( index == KART_FINISH_INDEX )
		{
			if ( FClassnameIs( checkpoints[i], "kart_finish" ) )
			{
				nFinish++;
			}
			else
			{
				Warning( "[kart] kart_checkpoint '%s' has index 0, which is the kart_finish's; checkpoints start at 1.\n", checkpoints[i]->GetDebugName() );
			}
			continue;
		}

		if ( index < 0 )
		{
			Warning( "[kart] kart_checkpoint '%s' has no valid index (%d); checkpoints start at 1.\n", checkpoints[i]->GetDebugName(), index );
			continue;
		}

		if ( index > KART_MAX_CHECKPOINT_INDEX )
		{
			Warning( "[kart] kart_checkpoint '%s' index %d is above the maximum of %d; it is ignored.\n", checkpoints[i]->GetDebugName(), index, KART_MAX_CHECKPOINT_INDEX );
			continue;
		}

		if ( index < iExpected )
		{
			Warning( "[kart] Duplicate kart_checkpoint index %d ('%s').\n", index, checkpoints[i]->GetDebugName() );
			continue;
		}

		if ( index > iExpected )
		{
			if ( index == iExpected + 1 )
				Warning( "[kart] Gap in kart_checkpoint indices: %d is missing.\n", iExpected );
			else
				Warning( "[kart] Gap in kart_checkpoint indices: %d to %d are missing.\n", iExpected, index - 1 );
		}

		iExpected = index + 1;
	}

	for ( int i = 0; i < checkpoints.Count(); i++ )
	{
		if ( checkpoints[i]->HasRespawnTargetName() && !checkpoints[i]->GetRespawnTarget() )
		{
			Warning( "[kart] %s '%s' respawn_target '%s' doesn't exist; karts respawn at its center.\n",
				checkpoints[i]->GetClassname(), checkpoints[i]->GetDebugName(), checkpoints[i]->GetRespawnTargetName() );
		}
	}

	if ( nFinish == 0 )
	{
		Warning( "[kart] Map has no kart_finish: laps can't be counted.\n" );
	}
	else if ( iExpected == 1 )
	{
		Warning( "[kart] Map has no kart_checkpoint: laps can't be counted.\n" );
	}
	else if ( nFinish > 1 )
	{
		Warning( "[kart] Map has %d kart_finish; only one start/finish line is supported.\n", nFinish );
	}

	for ( int i = 1; i < starts.Count(); i++ )
	{
		if ( starts[i]->GetGrid() == starts[i - 1]->GetGrid() )
		{
			Warning( "[kart] Duplicate kart_start grid slot %d.\n", starts[i]->GetGrid() );
		}
	}

	if ( starts.Count() < gpGlobals->maxClients )
	{
		Warning( "[kart] Map has %d kart_start for %d maxplayers; the rest spawn on deathmatch spawns.\n", starts.Count(), gpGlobals->maxClients );
	}
}

// ##################################################################################
//	>> Level hooks and debug drawing
// ##################################################################################
class CKartRaceSystem : public CAutoGameSystemPerFrame
{
public:
	CKartRaceSystem() : CAutoGameSystemPerFrame( "CKartRaceSystem" )
	{
		m_flNextDebugDraw = 0.0f;
		m_flNextCountPrint = 0.0f;
		m_nLastProjectiles = m_nLastHazards = -1;
	}

	virtual void LevelInitPostEntity( void )
	{
		m_flNextDebugDraw = 0.0f;

		// With a manager, its Activate has validated already.
		if ( !KartRaceManager() )
		{
			KartRace_ValidateMap();
		}
	}

	virtual void FrameUpdatePostEntityThink( void )
	{
		if ( !kart_debug_server.GetBool() )
			return;

		// Live kart projectiles and hazards, about once a second
		if ( gpGlobals->curtime >= m_flNextCountPrint )
		{
			m_flNextCountPrint = gpGlobals->curtime + 1.0f;
			int nProjectiles = 0, nHazards = 0;
			for ( CBaseEntity *pEnt = gEntList.FindEntityByClassname( NULL, KART_PROJECTILE_CLASSNAMES ); pEnt; pEnt = gEntList.FindEntityByClassname( pEnt, KART_PROJECTILE_CLASSNAMES ) )
			{
				nProjectiles++;
			}
			for ( CBaseEntity *pEnt = gEntList.FindEntityByClassname( NULL, "kart_hazard_*" ); pEnt; pEnt = gEntList.FindEntityByClassname( pEnt, "kart_hazard_*" ) )
			{
				nHazards++;
			}
			if ( nProjectiles != m_nLastProjectiles || nHazards != m_nLastHazards )
			{
				m_nLastProjectiles = nProjectiles;
				m_nLastHazards = nHazards;
				Msg( "kart items: %d projectiles, %d hazards live\n", nProjectiles, nHazards );
			}
		}

		if ( gpGlobals->curtime < m_flNextDebugDraw )
			return;

		m_flNextDebugDraw = gpGlobals->curtime + KART_DEBUG_DRAW_INTERVAL;
		DrawDebug( KART_DEBUG_DRAW_INTERVAL + 0.05f );
	}

private:
	void DrawDebug( float flDuration )
	{
		char szText[64];

		CUtlVector< CKartCheckpoint * > checkpoints;
		GatherCheckpoints( checkpoints );
		for ( int i = 0; i < checkpoints.Count(); i++ )
		{
			CKartCheckpoint *pCheckpoint = checkpoints[i];
			bool bFinish = ( pCheckpoint->GetIndex() == KART_FINISH_INDEX && FClassnameIs( pCheckpoint, "kart_finish" ) );

			if ( bFinish )
			{
				NDebugOverlay::EntityBounds( pCheckpoint, 255, 255, 255, 24, flDuration );
				Q_snprintf( szText, sizeof( szText ), "finish (0)" );
			}
			else
			{
				NDebugOverlay::EntityBounds( pCheckpoint, 255, 200, 0, 24, flDuration );
				Q_snprintf( szText, sizeof( szText ), "checkpoint %d", pCheckpoint->GetIndex() );
			}
			NDebugOverlay::EntityTextAtPosition( pCheckpoint->WorldSpaceCenter(), 0, szText, flDuration );
		}

		CUtlVector< CKartStart * > starts;
		GatherStarts( starts );
		for ( int i = 0; i < starts.Count(); i++ )
		{
			CKartStart *pStart = starts[i];
			Vector vecForward;
			AngleVectors( pStart->GetAbsAngles(), &vecForward );

			NDebugOverlay::BoxAngles( pStart->GetAbsOrigin(), KART_HULL_MIN, KART_HULL_MAX, pStart->GetAbsAngles(), 0, 200, 255, 24, flDuration );
			NDebugOverlay::Line( pStart->GetAbsOrigin(), pStart->GetAbsOrigin() + vecForward * 48.0f, 0, 200, 255, true, flDuration );
			Q_snprintf( szText, sizeof( szText ), "grid %d", pStart->GetGrid() );
			NDebugOverlay::EntityTextAtPosition( pStart->GetAbsOrigin() + Vector( 0, 0, KART_HULL_MAX.z ), 0, szText, flDuration );
		}

		DrawKartAttachments( flDuration );

		CKartRaceManager *pManager = KartRaceManager();
		if ( !pManager )
			return;

		if ( kart_debug_server.GetInt() >= 2 )
		{
			DrawRacingLine( pManager->GetRacingLine(), flDuration );
		}

		if ( !pManager->HasRoute() )
			return;

		// The route progress is measured along.
		for ( int i = 0; i < pManager->GetRouteCount(); i++ )
		{
			int iNext = ( i + 1 ) % pManager->GetRouteCount();
			NDebugOverlay::Line( pManager->GetRouteCenter( i ), pManager->GetRouteCenter( iNext ), 255, 200, 0, true, flDuration );
		}

		// Each kart's race state above it.
		for ( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			CHL2MP_Player *pPlayer = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
			if ( !pPlayer || !pPlayer->IsInKart() || !pPlayer->IsAlive() )
				continue;

			Q_snprintf( szText, sizeof( szText ), "P%d  lap %d/%d  next %d  %.3f%s", pPlayer->GetKartRacePosition(), pPlayer->GetKartLap(), pManager->GetLaps(),
				pPlayer->GetKartNextCheckpoint(), pPlayer->GetKartProgress(), pPlayer->IsKartFinished() ? "  finished" : "" );
			NDebugOverlay::EntityTextAtPosition( pPlayer->GetAbsOrigin() + Vector( 0, 0, KART_HULL_MAX.z + 16.0f ), 0, szText, flDuration );
		}
	}

	// Each kart model's attachments (see kart_shareddefs.h): a short axis cross
	// (red forward, green left, blue up) and the name. Missing ones are listed
	// above the kart in red.
	void DrawKartAttachments( float flDuration )
	{
		static const char *s_pszAttachments[] =
		{
			"wheel_fl", "wheel_fr", "wheel_rl", "wheel_rr", "exhaust", "vehicle_driver_eyes", "item_hold",
		};

		for ( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			CHL2MP_Player *pPlayer = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
			if ( !pPlayer || !pPlayer->IsInKart() || !pPlayer->IsAlive() )
				continue;

			char szMissing[128] = "";
			for ( int j = 0; j < ARRAYSIZE( s_pszAttachments ); j++ )
			{
				Vector vecOrigin, vecForward, vecRight, vecUp;
				QAngle angAttachment;
				int iAttachment = pPlayer->LookupAttachment( s_pszAttachments[j] );
				if ( iAttachment <= 0 || !pPlayer->GetAttachment( iAttachment, vecOrigin, angAttachment ) )
				{
					Q_strncat( szMissing, " ", sizeof( szMissing ) );
					Q_strncat( szMissing, s_pszAttachments[j], sizeof( szMissing ) );
					continue;
				}

				AngleVectors( angAttachment, &vecForward, &vecRight, &vecUp );
				NDebugOverlay::Line( vecOrigin, vecOrigin + vecForward * 8.0f, 255, 0, 0, true, flDuration );
				NDebugOverlay::Line( vecOrigin, vecOrigin - vecRight * 8.0f, 0, 255, 0, true, flDuration );
				NDebugOverlay::Line( vecOrigin, vecOrigin + vecUp * 8.0f, 0, 0, 255, true, flDuration );
				NDebugOverlay::Text( vecOrigin, s_pszAttachments[j], false, flDuration );
			}

			if ( szMissing[0] )
			{
				char szText[160];
				Q_snprintf( szText, sizeof( szText ), "missing attachments:%s", szMissing );
				NDebugOverlay::EntityTextAtPosition( pPlayer->GetAbsOrigin() + Vector( 0, 0, KART_HULL_MAX.z + 32.0f ), 0, szText, flDuration, 255, 64, 64, 255 );
			}
		}
	}

	// The spline in green, the width bounds either side of it and each node.
	void DrawRacingLine( const CKartRacingLine &line, float flDuration )
	{
		if ( !line.IsValid() )
			return;

		char szText[96];
		const Vector vecUp( 0, 0, 1 );

		for ( int i = 0; i < line.GetSampleCount(); i++ )
		{
			const KartRacingLinePoint_t &a = line.GetSample( i );
			const KartRacingLinePoint_t &b = line.GetSample( ( i + 1 ) % line.GetSampleCount() );

			Vector vecRightA = CrossProduct( a.dir, vecUp );
			Vector vecRightB = CrossProduct( b.dir, vecUp );
			VectorNormalize( vecRightA );
			VectorNormalize( vecRightB );

			NDebugOverlay::Line( a.pos, b.pos, 0, 255, 0, true, flDuration );
			NDebugOverlay::Line( a.pos + vecRightA * a.width, b.pos + vecRightB * b.width, 0, 128, 0, true, flDuration );
			NDebugOverlay::Line( a.pos - vecRightA * a.width, b.pos - vecRightB * b.width, 0, 128, 0, true, flDuration );
		}

		for ( int i = 0; i < line.GetNodeCount(); i++ )
		{
			CKartPathNode *pNode = line.GetNode( i );
			if ( !pNode )
				continue;

			KartRacingLinePoint_t point;
			line.GetPoint( line.GetNodeDistance( i ), point );
			Vector vecRight = CrossProduct( point.dir, vecUp );
			VectorNormalize( vecRight );

			NDebugOverlay::Cross3D( pNode->GetAbsOrigin(), 12.0f, 0, 255, 0, true, flDuration );
			NDebugOverlay::Line( pNode->GetAbsOrigin() - vecRight * pNode->GetWidth(), pNode->GetAbsOrigin() + vecRight * pNode->GetWidth(), 0, 255, 0, true, flDuration );

			Q_snprintf( szText, sizeof( szText ), "%s%s  w %.0f  speed %.2f%s", i == 0 ? "start  " : "", pNode->GetDebugName(), pNode->GetWidth(),
				pNode->GetSpeedScale(), pNode->IsDriftHint() ? "  drift" : "" );
			NDebugOverlay::Text( pNode->GetAbsOrigin() + Vector( 0, 0, 24 ), szText, false, flDuration );
		}
	}

	float m_flNextDebugDraw;
	float m_flNextCountPrint;
	int m_nLastProjectiles, m_nLastHazards;
};

static CKartRaceSystem g_KartRaceSystem;

// ##################################################################################
//	>> kart_race_dump
// ##################################################################################
CON_COMMAND( kart_race_dump, "Print the kart race setup parsed from the map (laps, track name, checkpoint order) and every kart's race state." )
{
	// Listen server host or rcon only: it prints to the server console.
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	CKartRaceManager *pManager = KartRaceManager();
	if ( !pManager )
	{
		Warning( "[kart] No kart_race_manager on this map.\n" );
		return;
	}

	// Pick up checkpoints created since the manager activated (ent_create).
	pManager->CollectCheckpoints();

	const char *pszTrack = pManager->GetTrackName();
	Msg( "[kart] Track '%s', %d laps, %d checkpoints in order:\n", ( pszTrack && pszTrack[0] ) ? pszTrack : "(unnamed)", pManager->GetLaps(), pManager->GetCheckpointCount() );

	float flStateLeft = HL2MPRules()->GetKartStateEndTime() > 0.0f ? HL2MPRules()->GetKartStateEndTime() - gpGlobals->curtime : 0.0f;
	Msg( "[kart] Race state %s, %.1fs left\n", KartRaceStateName( HL2MPRules()->GetKartRaceState() ), MAX( flStateLeft, 0.0f ) );

	for ( int i = 0; i < pManager->GetCheckpointCount(); i++ )
	{
		CKartCheckpoint *pCheckpoint = pManager->GetCheckpoint( i );
		if ( !pCheckpoint )
			continue;

		const Vector &vecCenter = pCheckpoint->WorldSpaceCenter();
		Msg( "  %2d: %-15s index %2d  '%s'  at (%.0f %.0f %.0f)\n", i, pCheckpoint->GetClassname(), pCheckpoint->GetIndex(),
			pCheckpoint->GetEntityName() != NULL_STRING ? STRING( pCheckpoint->GetEntityName() ) : "",
			vecCenter.x, vecCenter.y, vecCenter.z );
	}

	pManager->BuildRacingLine();
	const CKartRacingLine &line = pManager->GetRacingLine();
	if ( line.IsValid() )
	{
		Msg( "[kart] Racing line: %d nodes, %.0f units, %d samples:\n", line.GetNodeCount(), line.GetLength(), line.GetSampleCount() );
		for ( int i = 0; i < line.GetNodeCount(); i++ )
		{
			CKartPathNode *pNode = line.GetNode( i );
			if ( !pNode )
				continue;

			const Vector &vecOrigin = pNode->GetAbsOrigin();
			Msg( "  %2d: '%s'  at %6.0f  width %4.0f  speed %.2f%s  (%.0f %.0f %.0f)\n", i, pNode->GetDebugName(), line.GetNodeDistance( i ),
				pNode->GetWidth(), pNode->GetSpeedScale(), pNode->IsDriftHint() ? "  drift" : "", vecOrigin.x, vecOrigin.y, vecOrigin.z );
		}
	}
	else
	{
		Msg( "[kart] No racing line (%d kart_path_node on the map).\n", CKartRacingLine::CountMapNodes() );
	}

	KartRace_ValidateMap();

	Msg( "[kart] Karts:\n" );
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CHL2MP_Player *pPlayer = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		if ( !pPlayer || !pPlayer->IsInKart() )
			continue;

		float flLapTime = 0.0f;
		if ( pPlayer->GetKartLap() > 0 && !pPlayer->IsKartFinished() )
		{
			flLapTime = gpGlobals->curtime - pPlayer->GetKartLapStartTime();
		}

		const char *pszStatus = "";
		if ( pPlayer->IsKartLateJoin() )
		{
			pszStatus = "  late join";
		}
		else if ( pPlayer->IsKartFinished() )
		{
			pszStatus = pPlayer->IsKartDNF() ? "  dnf" : "  finished";
		}

		Msg( "  pos %2d  %-24s lap %2d/%d  next %2d  progress %7.3f  lap %7.2fs  best %7.2fs  total %7.2fs%s\n",
			pPlayer->GetKartRacePosition(), pPlayer->GetPlayerName(), pPlayer->GetKartLap(), pManager->GetLaps(), pPlayer->GetKartNextCheckpoint(),
			pPlayer->GetKartProgress(), flLapTime, pPlayer->GetKartBestLap(), pPlayer->GetKartTotalTime(), pszStatus );
	}
}

// ##################################################################################
//	>> kart_race_reset
// ##################################################################################
CON_COMMAND( kart_race_reset, "Put every kart back to the start of the race where it stands: lap 0, waiting for the start/finish line. A finished race runs again." )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	CKartRaceManager *pManager = KartRaceManager();
	if ( !pManager )
	{
		Warning( "[kart] No kart_race_manager on this map.\n" );
		return;
	}

	pManager->ResetRace();
	HL2MPRules()->OnKartRaceReset();
	Msg( "[kart] Race state reset.\n" );
}
