//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Agent karts. See kart_agent.h and docs/agent-sdk.md.
//
//			Console commands, registered only with -kartagent on the command
//			line and usable only from the server console or rcon:
//
//			kart_agent_state [full]		the race as one line of JSON after the
//										prefix KART_AGENT_PREFIX "state "
//			kart_agent_track			the map's race setup the same way:
//										checkpoints, grid and the racing line
//			kart_agent_add [name]		adds an agent kart
//			kart_agent_kick [player|all]
//			kart_agent_input <player> <throttle> <steer> <buttons> [ticks]
//			kart_agent_ready [player|all] [0|1]	"all" also releases a grid
//										held by kart_agent_hold 1
//			kart_agent_teleport <player> x y z yaw [speed]
//			kart_agent_give <player> <item> [uses]
//			kart_agent_hit <player> spin|stun
//			kart_agent_checkpoint <player> <lap> <checkpoint>
//			kart_agent_step <ticks>		runs exactly that many ticks, freezes the
//										game and prints the state ("stepped")
//			kart_agent_pause <0|1>		freezes the game, or lets it run again
//			kart_agent_hold, kart_agent_step_batch		console variables
//
//			Stepping: a dedicated server can't be paused from its console
//			(setpause needs a client), so the game is frozen with host_framerate
//			instead, which fixes the game time a server frame covers. A tiny
//			value freezes the game while the console still answers; a whole
//			number of tick intervals runs exactly that many ticks in a frame.
//			Freezing a running game takes a moment and a tick or two (see
//			CKartAgentSystem); from then on every step is exact.
//			Rcon is only served on game ticks, so a frozen server answers on
//			its terminal only.
//
//			<player> is an entity index or a name. Every command answers with
//			one line starting with the prefix, "ok ..." or "error ...".
//
//=============================================================================//

#include "cbase.h"
#include "kart_agent.h"
#include "kart_bot.h"
#include "hl2mp_player.h"
#include "hl2mp_gamerules.h"
#include "kart_race_entities.h"
#include "kart_item_box.h"
#include "kart_items.h"
#include "kart_shareddefs.h"
#include "igamesystem.h"
#include "in_buttons.h"
#include "tier0/icommandline.h"
#include "inetchannelinfo.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define KART_AGENT_PREFIX			"[kart_agent] "

// kart_agent_input buttons.
#define KART_AGENT_BUTTON_DRIFT		1	// hop, and drift while held
#define KART_AGENT_BUTTON_ITEM		2	// use the held item (one press per command)
#define KART_AGENT_BUTTON_LOOKBACK	4	// with item: use it backward
#define KART_AGENT_BUTTON_RESPAWN	8	// back to the last checkpoint (one press per command)

// Ticks an input holds when the command names none, and the most it may.
#define KART_AGENT_DEFAULT_TICKS	33
#define KART_AGENT_MAX_TICKS		4000

// Longest piece of a JSON line handed to Msg at once.
#define KART_AGENT_PRINT_CHUNK		1000

bool KartAgent_IsEnabled( void )
{
	static int s_nEnabled = -1;
	if ( s_nEnabled < 0 )
	{
		s_nEnabled = CommandLine()->CheckParm( "-kartagent" ) ? 1 : 0;
	}
	return s_nEnabled == 1;
}

//-----------------------------------------------------------------------------
// One agent's input, by entity index. The user id tells a new player in the
// slot from the agent that had it.
//-----------------------------------------------------------------------------
struct KartAgentSlot_t
{
	int		nUserID;		// 0: the slot's player is no agent
	bool	bReady;
	float	flThrottle;		// -1 .. 1
	float	flSteer;		// -1 left .. 1 right
	int		nButtons;		// KART_AGENT_BUTTON_*
	int		nTicksLeft;		// ticks the input still holds
	bool	bFirstTick;		// the command's first tick: the one-press buttons fire
};

static KartAgentSlot_t s_KartAgents[MAX_PLAYERS + 1];

static KartAgentSlot_t *KartAgent_GetSlot( CBasePlayer *pPlayer )
{
	if ( !pPlayer || !KartAgent_IsEnabled() )
		return NULL;

	int i = pPlayer->entindex();
	if ( i < 1 || i > MAX_PLAYERS || s_KartAgents[i].nUserID == 0 || s_KartAgents[i].nUserID != pPlayer->GetUserID() )
		return NULL;

	return &s_KartAgents[i];
}

bool KartAgent_IsAgent( CBasePlayer *pPlayer )
{
	return KartAgent_GetSlot( pPlayer ) != NULL;
}

int KartAgent_Count( void )
{
	if ( !KartAgent_IsEnabled() )
		return 0;

	int nAgents = 0;
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		if ( KartAgent_IsAgent( UTIL_PlayerByIndex( i ) ) )
		{
			nAgents++;
		}
	}
	return nAgents;
}

// Created with the commands (CKartAgentSystem::Init), NULL without -kartagent.
static ConVar *s_pKartAgentHold = NULL;
static ConVar *s_pKartAgentStepBatch = NULL;
// kart_agent_ready all was sent while waiting: the held grid may go.
static bool s_bKartAgentGo = false;

bool KartAgent_HoldsGrid( void )
{
	if ( !KartAgent_IsEnabled() )
		return false;

	if ( s_pKartAgentHold && s_pKartAgentHold->GetBool() && !s_bKartAgentGo )
		return true;

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		KartAgentSlot_t *pSlot = KartAgent_GetSlot( UTIL_PlayerByIndex( i ) );
		if ( pSlot && !pSlot->bReady )
			return true;
	}
	return false;
}

bool KartAgent_GridReleased( void )
{
	return KartAgent_IsEnabled() && !KartAgent_HoldsGrid() && ( s_bKartAgentGo || KartAgent_Count() > 0 );
}

// Game time one server frame covers while frozen: far too little to ever add
// up to a tick.
#define KART_AGENT_FROZEN_FRAMETIME	1e-12f

// Freezing (see CKartAgentSystem): the fraction of a tick added per frame, and
// the frames it is added for once a tick has run. A frame more or less leaves
// 0.75 to 0.9 of a tick.
#define KART_AGENT_PARK_SLICE		0.05f
#define KART_AGENT_PARK_FRAMES		16

static void KartAgent_PrintState( bool bFull, const char *pszKind );

//-----------------------------------------------------------------------------
// Queues each agent's usercmd before the players simulate, as the kart bot
// system does for bots, and counts kart_agent_step's ticks down.
//-----------------------------------------------------------------------------
class CKartAgentSystem : public CAutoGameSystemPerFrame
{
public:
	CKartAgentSystem() : CAutoGameSystemPerFrame( "CKartAgentSystem" )
	{
		m_nFreeze = FREEZE_NONE;
		m_bStepFullState = false;
		m_nStepTicksLeft = 0;
		m_nStepOvershoot = 0;
		m_nLastRaceState = KART_RACE_STATE_NONE;
	}

	virtual bool Init( void );

	virtual void LevelInitPostEntity( void )
	{
		m_nLastRaceState = KART_RACE_STATE_NONE;
		s_bKartAgentGo = false;
	}

	virtual void FrameUpdatePreEntityThink( void )
	{
		if ( !KartAgent_IsEnabled() || engine->IsPaused() )
			return;

		// A grid that has started needs a new kart_agent_ready for the next race.
		int nRaceState = HL2MPRules() ? HL2MPRules()->GetKartRaceState() : KART_RACE_STATE_NONE;
		bool bGridLeft = ( m_nLastRaceState == KART_RACE_STATE_WAITING && nRaceState != KART_RACE_STATE_WAITING );
		m_nLastRaceState = nRaceState;
		if ( bGridLeft )
		{
			s_bKartAgentGo = false;
		}

		for ( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			CHL2MP_Player *pAgent = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
			KartAgentSlot_t *pSlot = KartAgent_GetSlot( pAgent );
			if ( !pSlot )
			{
				s_KartAgents[i].nUserID = 0;
				continue;
			}

			if ( bGridLeft )
			{
				pSlot->bReady = false;
			}

			if ( !pAgent->IsConnected() )
				continue;

			CUserCmd cmd;
			BuildCommand( pAgent, *pSlot, cmd );
			pAgent->ProcessUsercmds( &cmd, 1, 1, 0, false );
		}
	}

	// Once per tick, after the entities: counts the step down.
	virtual void FrameUpdatePostEntityThink( void )
	{
		switch ( m_nFreeze )
		{
		case FREEZE_NONE:
		case FREEZE_FRAME:
			// Running freely, or the rest of the frame the freeze came in:
			// its ticks were already due.
			return;

		case FREEZE_TICK:
			{
				// The slices added up to a tick: next to nothing is left over.
				// KART_AGENT_PARK_FRAMES more slices park the leftover.
				m_nFreeze = FREEZE_PARK;
				engine->ServerCommand( UTIL_VarArgs( "wait %d;kart_agent_settle\n", KART_AGENT_PARK_FRAMES ) );
			}
			return;

		case FREEZE_PARK:
			// One slice too many: the leftover is short of where it should
			// be, which only makes the frozen server's frames longer.
			return;
		}

		if ( m_nStepTicksLeft <= 0 )
		{
			// A tick no step asked for. Can't happen while the leftover is parked.
			m_nStepOvershoot++;
			return;
		}

		m_nStepTicksLeft--;
		PlanFrame();
		if ( m_nStepTicksLeft == 0 )
		{
			KartAgent_PrintState( m_bStepFullState, "stepped" );
		}
	}

	// False while the game isn't frozen yet (it is being frozen now if it ran
	// freely): the step has to be asked for again on the next server frame.
	bool Step( int nTicks, bool bFullState )
	{
		if ( m_nFreeze != FREEZE_DONE )
		{
			if ( m_nFreeze == FREEZE_NONE )
			{
				SetFrozen( true );
			}
			return false;
		}

		m_bStepFullState = bFullState;
		m_nStepTicksLeft = nTicks;
		PlanFrame();
		return true;
	}

	void SetFrozen( bool bFrozen )
	{
		ConVarRef host_framerate( "host_framerate" );
		m_nStepTicksLeft = 0;
		if ( !bFrozen )
		{
			// As a float: the integer setter sees 0 already and does nothing.
			m_nFreeze = FREEZE_NONE;
			host_framerate.SetValue( 0.0f );
		}
		else if ( m_nFreeze == FREEZE_NONE )
		{
			// "wait" holds the rest of the command buffer back until the next frame.
			m_nFreeze = FREEZE_FRAME;
			host_framerate.SetValue( KART_AGENT_FROZEN_FRAMETIME );
			engine->ServerCommand( "wait;kart_agent_settle\n" );
		}
	}

	// kart_agent_settle: the server frame the freeze waited for has come.
	void Settle( void )
	{
		ConVarRef host_framerate( "host_framerate" );
		if ( m_nFreeze == FREEZE_FRAME )
		{
			m_nFreeze = FREEZE_TICK;
			host_framerate.SetValue( KART_AGENT_PARK_SLICE * gpGlobals->interval_per_tick );
		}
		else if ( m_nFreeze == FREEZE_PARK )
		{
			m_nFreeze = FREEZE_DONE;
			host_framerate.SetValue( KART_AGENT_FROZEN_FRAMETIME );
		}
	}

	bool IsFrozen( void ) const { return m_nFreeze != FREEZE_NONE; }
	bool IsSettling( void ) const { return m_nFreeze != FREEZE_NONE && m_nFreeze != FREEZE_DONE; }
	int GetStepTicksLeft( void ) const { return m_nStepTicksLeft; }
	int GetStepOvershoot( void ) const { return m_nStepOvershoot; }

private:
	// Freezing the game, in server frames. The engine adds host_framerate of
	// game time per frame to what the last tick left over, runs
	// floor( sum / tick interval ) ticks and sleeps until the next tick is due.
	//
	//	FREEZE_FRAME	the frame the freeze came in still runs the ticks it owed
	//	FREEZE_TICK		small slices of a tick per frame until one runs: the
	//					leftover is now known, next to nothing
	//	FREEZE_PARK		more slices, until the leftover is most of a tick
	//	FREEZE_DONE		frozen: next to nothing per frame, or a step's ticks
	//
	// With the leftover parked at 0.75 to 0.9 of a tick, a frame given n tick
	// intervals runs exactly n ticks whatever the rounding, and a frozen
	// server sleeps 2 to 4 ms a frame instead of a whole tick, so its console
	// answers that much faster.
	enum
	{
		FREEZE_NONE = 0,
		FREEZE_FRAME,
		FREEZE_TICK,
		FREEZE_PARK,
		FREEZE_DONE,
	};

	// The game time the next server frame covers: the step's next ticks
	// (kart_agent_step_batch at most), or next to nothing when it is done.
	void PlanFrame( void )
	{
		ConVarRef host_framerate( "host_framerate" );
		int nTicks = MIN( m_nStepTicksLeft, s_pKartAgentStepBatch ? MAX( s_pKartAgentStepBatch->GetInt(), 1 ) : 1 );
		host_framerate.SetValue( nTicks > 0 ? nTicks * gpGlobals->interval_per_tick : KART_AGENT_FROZEN_FRAMETIME );
	}

	void BuildCommand( CHL2MP_Player *pAgent, KartAgentSlot_t &slot, CUserCmd &cmd );

	int m_nFreeze;				// FREEZE_*
	bool m_bStepFullState;		// print the items too when the step is done
	int m_nStepTicksLeft;
	int m_nStepOvershoot;		// ticks that ran beyond a step, ever
	int m_nLastRaceState;
};

static CKartAgentSystem g_KartAgentSystem;

void CKartAgentSystem::BuildCommand( CHL2MP_Player *pAgent, KartAgentSlot_t &slot, CUserCmd &cmd )
{
	cmd.Reset();
	cmd.command_number = gpGlobals->tickcount;
	cmd.tick_count = gpGlobals->tickcount;
	cmd.random_seed = RandomInt( 0, 0x7fffffff );
	cmd.viewangles = pAgent->EyeAngles();

	if ( pAgent->IsObserver() )
		return;

	if ( !pAgent->IsAlive() )
	{
		// Killed from the console: tap jump to respawn, as the bots do.
		cmd.buttons = ( ( gpGlobals->tickcount / 8 ) & 1 ) ? IN_JUMP : 0;
		return;
	}

	if ( pAgent->IsInKart() )
	{
		cmd.viewangles = QAngle( 0.0f, pAgent->GetKartYaw(), 0.0f );
	}

	// The input has run out: neutral, so a script that died leaves no kart at
	// full throttle.
	if ( slot.nTicksLeft <= 0 )
		return;

	// Held on the grid or at the results: the input waits, as a held key would.
	if ( pAgent->GetFlags() & FL_FROZEN )
		return;

	slot.nTicksLeft--;

	cmd.forwardmove = slot.flThrottle * KART_FULL_MOVE;
	cmd.sidemove = slot.flSteer * KART_FULL_MOVE;
	if ( slot.nButtons & KART_AGENT_BUTTON_DRIFT )
	{
		cmd.buttons |= IN_JUMP;
	}

	if ( slot.bFirstTick )
	{
		slot.bFirstTick = false;
		if ( slot.nButtons & KART_AGENT_BUTTON_ITEM )
		{
			cmd.buttons |= ( slot.nButtons & KART_AGENT_BUTTON_LOOKBACK ) ? IN_ATTACK2 : IN_ATTACK;
		}
		if ( slot.nButtons & KART_AGENT_BUTTON_RESPAWN )
		{
			// The player's own command, with its cooldown and its checks.
			CCommand args;
			args.Tokenize( "kart_respawn" );
			pAgent->ClientCommand( args );
		}
	}
}

//-----------------------------------------------------------------------------
// A growing string, printed as one console line in pieces Msg can take.
//-----------------------------------------------------------------------------
class CKartAgentJson
{
public:
	void Add( PRINTF_FORMAT_STRING const char *pszFormat, ... ) FMTFUNCTION( 2, 3 )
	{
		char szText[1024];
		va_list args;
		va_start( args, pszFormat );
		Q_vsnprintf( szText, sizeof( szText ), pszFormat, args );
		va_end( args );
		m_Text.AddMultipleToTail( Q_strlen( szText ), szText );
	}

	// "text", escaped.
	void AddString( const char *pszText )
	{
		Add( "\"" );
		for ( const char *p = pszText; *p; p++ )
		{
			unsigned char c = (unsigned char)*p;
			if ( c == '"' || c == '\\' )
			{
				Add( "\\%c", c );
			}
			else if ( c < 0x20 )
			{
				Add( "\\u%04x", c );
			}
			else
			{
				m_Text.AddToTail( *p );
			}
		}
		Add( "\"" );
	}

	void AddVector( const Vector &vec )
	{
		Add( "[%.2f,%.2f,%.2f]", vec.x, vec.y, vec.z );
	}

	// Drops a trailing comma, to close a list.
	void EndList( const char *pszClose )
	{
		if ( m_Text.Count() && m_Text.Tail() == ',' )
		{
			m_Text.RemoveMultipleFromTail( 1 );
		}
		Add( "%s", pszClose );
	}

	void Print( const char *pszKind )
	{
		Msg( KART_AGENT_PREFIX "%s ", pszKind );
		char szChunk[KART_AGENT_PRINT_CHUNK + 1];
		for ( int i = 0; i < m_Text.Count(); i += KART_AGENT_PRINT_CHUNK )
		{
			int nLength = MIN( KART_AGENT_PRINT_CHUNK, m_Text.Count() - i );
			Q_memcpy( szChunk, m_Text.Base() + i, nLength );
			szChunk[nLength] = '\0';
			Msg( "%s", szChunk );
		}
		Msg( "\n" );
	}

private:
	CUtlVector< char > m_Text;
};

static void KartAgent_Ok( PRINTF_FORMAT_STRING const char *pszFormat, ... ) FMTFUNCTION( 1, 2 );
static void KartAgent_Ok( const char *pszFormat, ... )
{
	char szText[512];
	va_list args;
	va_start( args, pszFormat );
	Q_vsnprintf( szText, sizeof( szText ), pszFormat, args );
	va_end( args );
	Msg( KART_AGENT_PREFIX "ok %s\n", szText );
}

static void KartAgent_Error( PRINTF_FORMAT_STRING const char *pszFormat, ... ) FMTFUNCTION( 1, 2 );
static void KartAgent_Error( const char *pszFormat, ... )
{
	char szText[512];
	va_list args;
	va_start( args, pszFormat );
	Q_vsnprintf( szText, sizeof( szText ), pszFormat, args );
	va_end( args );
	Msg( KART_AGENT_PREFIX "error %s\n", szText );
}

// The server console, rcon or a listen server's host only: never a client
// that connected. (UTIL_IsCommandIssuedByServerAdmin takes entity 1 for the
// host, which a bot can be.)
static bool KartAgent_CheckCaller( void )
{
	if ( !KartAgent_IsEnabled() )
		return false;

	int iCaller = UTIL_GetCommandClientIndex();
	if ( iCaller <= 0 )
		return true;

	if ( engine->IsDedicatedServer() )
		return false;

	INetChannelInfo *pNet = engine->GetPlayerNetInfo( iCaller );
	return pNet && pNet->IsLoopback();
}

static bool KartAgent_IsNumber( const char *pszText )
{
	if ( !pszText[0] )
		return false;
	for ( const char *p = pszText; *p; p++ )
	{
		if ( !V_isdigit( *p ) )
			return false;
	}
	return true;
}

// The player named by an entity index or a name; prints the error and
// returns NULL when there is none.
static CHL2MP_Player *KartAgent_FindPlayer( const char *pszWho )
{
	CHL2MP_Player *pFound = NULL;
	if ( KartAgent_IsNumber( pszWho ) )
	{
		int i = Q_atoi( pszWho );
		if ( i >= 1 && i <= gpGlobals->maxClients )
		{
			pFound = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		}
	}
	else
	{
		for ( int i = 1; i <= gpGlobals->maxClients && !pFound; i++ )
		{
			CBasePlayer *pPlayer = UTIL_PlayerByIndex( i );
			if ( pPlayer && !Q_stricmp( pPlayer->GetPlayerName(), pszWho ) )
			{
				pFound = ToHL2MPPlayer( pPlayer );
			}
		}
	}

	if ( !pFound || !pFound->IsConnected() )
	{
		KartAgent_Error( "no player '%s'", pszWho );
		return NULL;
	}
	return pFound;
}

static const char *KartAgent_KindName( CHL2MP_Player *pPlayer )
{
	if ( KartAgent_IsAgent( pPlayer ) )
		return "agent";
	return pPlayer->IsFakeClient() ? "bot" : "human";
}

static const char *KartAgent_HitName( int nHitState )
{
	switch ( nHitState )
	{
	case KART_HIT_SPINOUT:	return "spinout";
	case KART_HIT_STUN:		return "stun";
	}
	return "none";
}

static inline float KartAgent_TimeLeft( float flEndTime )
{
	return MAX( flEndTime - gpGlobals->curtime, 0.0f );
}

static inline const char *KartAgent_Bool( bool bValue )
{
	return bValue ? "true" : "false";
}

//-----------------------------------------------------------------------------
// kart_agent_state
//-----------------------------------------------------------------------------
static void KartAgent_AddKart( CKartAgentJson &json, CHL2MP_Player *pPlayer, CKartRaceManager *pManager )
{
	const Vector &vecOrigin = pPlayer->GetAbsOrigin();
	const Vector &vecVelocity = pPlayer->GetAbsVelocity();
	const bool bKart = pPlayer->IsInKart();
	KartAgentSlot_t *pSlot = KartAgent_GetSlot( pPlayer );

	json.Add( "{\"index\":%d,\"userid\":%d,\"name\":", pPlayer->entindex(), pPlayer->GetUserID() );
	json.AddString( pPlayer->GetPlayerName() );
	json.Add( ",\"kind\":\"%s\",\"kart\":%s,\"alive\":%s,\"spectating\":%s,\"frozen\":%s,\"ready\":%s", KartAgent_KindName( pPlayer ),
		KartAgent_Bool( bKart ), KartAgent_Bool( pPlayer->IsAlive() ), KartAgent_Bool( pPlayer->IsObserver() ),
		KartAgent_Bool( ( pPlayer->GetFlags() & FL_FROZEN ) != 0 ), KartAgent_Bool( pSlot ? pSlot->bReady : pPlayer->IsReady() ) );

	json.Add( ",\"origin\":" );
	json.AddVector( vecOrigin );
	json.Add( ",\"angles\":[%.2f,%.2f,%.2f]", pPlayer->GetAbsAngles().x, bKart ? pPlayer->GetKartYaw() : pPlayer->GetAbsAngles().y, pPlayer->GetAbsAngles().z );
	json.Add( ",\"velocity\":" );
	json.AddVector( vecVelocity );
	json.Add( ",\"speed\":%.2f,\"kart_speed\":%.2f,\"on_ground\":%s", vecVelocity.Length(), pPlayer->GetKartSpeed(),
		KartAgent_Bool( ( pPlayer->GetFlags() & FL_ONGROUND ) != 0 ) );

	float flLapTime = 0.0f;
	if ( pPlayer->GetKartLap() > 0 && !pPlayer->IsKartFinished() )
	{
		flLapTime = gpGlobals->curtime - pPlayer->GetKartLapStartTime();
	}
	json.Add( ",\"lap\":%d,\"checkpoint\":%d,\"progress\":%.4f,\"position\":%d,\"racing\":%s,\"late_join\":%s", pPlayer->GetKartLap(),
		pPlayer->GetKartNextCheckpoint(), pPlayer->GetKartProgress(), pPlayer->GetKartRacePosition(),
		KartAgent_Bool( CKartRaceManager::IsRacing( pPlayer ) ), KartAgent_Bool( pPlayer->IsKartLateJoin() ) );
	json.Add( ",\"finished\":%s,\"dnf\":%s,\"finish_time\":%.3f,\"best_lap\":%.3f,\"lap_time\":%.3f,\"wrong_way\":%s", KartAgent_Bool( pPlayer->IsKartFinished() ),
		KartAgent_Bool( pPlayer->IsKartDNF() ), pPlayer->GetKartTotalTime(), pPlayer->GetKartBestLap(), flLapTime, KartAgent_Bool( pPlayer->IsKartWrongWay() ) );

	json.Add( ",\"item\":\"%s\",\"item_count\":%d,\"roulette\":%.2f,\"buffer\":%.2f", KartItem_GetName( pPlayer->GetKartItem() ), pPlayer->GetKartItemCount(),
		KartAgent_TimeLeft( pPlayer->GetKartRouletteEnd() ), KartAgent_TimeLeft( pPlayer->GetKartBufferEndTime() ) );
	json.Add( ",\"drift\":%d,\"drift_time\":%.3f,\"drift_charge\":%.3f,\"drift_tier\":%d,\"hop\":%.3f", pPlayer->GetKartDriftDir(), pPlayer->GetKartDriftTime(),
		pPlayer->GetKartDriftCharge(), pPlayer->GetKartDriftTier(), pPlayer->GetKartHopTime() );
	json.Add( ",\"boost\":%.3f,\"boost_scale\":%.3f,\"draft\":%s,\"hit\":\"%s\",\"hit_left\":%.3f", KartAgent_TimeLeft( pPlayer->GetKartBoostEndTime() ),
		pPlayer->IsKartBoosting() ? pPlayer->GetKartBoostScale() : 1.0f, KartAgent_Bool( pPlayer->IsInKartDraft() ),
		KartAgent_HitName( pPlayer->GetKartHitState() ), pPlayer->IsKartHit() ? KartAgent_TimeLeft( pPlayer->GetKartHitEndTime() ) : 0.0f );

	// Where it is on the bots' racing line: distance along it, and how far to
	// the right of it (negative: left).
	KartRacingLinePoint_t point;
	if ( pManager && pManager->GetNearestRacingLinePoint( vecOrigin, point ) )
	{
		Vector vecDelta = vecOrigin - point.pos;
		float flRight = vecDelta.x * point.dir.y - vecDelta.y * point.dir.x;
		json.Add( ",\"line_distance\":%.1f,\"line_offset\":%.1f", point.distance, flRight );
	}
	else
	{
		json.Add( ",\"line_distance\":null,\"line_offset\":null" );
	}

	if ( pSlot )
	{
		json.Add( ",\"input_ticks\":%d", pSlot->nTicksLeft );
	}
	json.Add( "}," );
}

static void KartAgent_AddEntities( CKartAgentJson &json, const char *pszClassname )
{
	for ( CBaseEntity *pEnt = gEntList.FindEntityByClassname( NULL, pszClassname ); pEnt; pEnt = gEntList.FindEntityByClassname( pEnt, pszClassname ) )
	{
		json.Add( "{\"class\":\"%s\",\"entindex\":%d,\"origin\":", pEnt->GetClassname(), pEnt->entindex() );
		json.AddVector( pEnt->GetAbsOrigin() );
		json.Add( ",\"velocity\":" );
		json.AddVector( pEnt->GetAbsVelocity() );

		CKartItemBox *pBox = dynamic_cast< CKartItemBox * >( pEnt );
		if ( pBox )
		{
			json.Add( ",\"available\":%s", KartAgent_Bool( pBox->IsAvailable() ) );
		}

		CBasePlayer *pOwner = ToBasePlayer( pEnt->GetOwnerEntity() );
		if ( pOwner )
		{
			json.Add( ",\"owner\":%d", pOwner->entindex() );
		}
		json.Add( "}," );
	}
}

// The race as one line of JSON. pszKind is the word after the prefix: "state",
// or "stepped" when a finished step prints it.
static void KartAgent_PrintState( bool bFull, const char *pszKind )
{

	CHL2MPRules *pRules = HL2MPRules();
	CKartRaceManager *pManager = KartRaceManager();
	int nState = pRules ? pRules->GetKartRaceState() : KART_RACE_STATE_NONE;
	float flEndTime = pRules ? pRules->GetKartStateEndTime() : 0.0f;

	CKartAgentJson json;
	json.Add( "{\"tick\":%d,\"time\":%.4f,\"tick_interval\":%.6f,\"paused\":%s,\"map\":", gpGlobals->tickcount, gpGlobals->curtime, gpGlobals->interval_per_tick,
		KartAgent_Bool( g_KartAgentSystem.IsFrozen() || engine->IsPaused() ) );
	json.AddString( STRING( gpGlobals->mapname ) );
	json.Add( ",\"settling\":%s,\"step_left\":%d,\"step_overshoot\":%d", KartAgent_Bool( g_KartAgentSystem.IsSettling() ),
		g_KartAgentSystem.GetStepTicksLeft(), g_KartAgentSystem.GetStepOvershoot() );
	json.Add( ",\"state\":\"%s\",\"state_left\":%.3f,\"laps\":%d,\"checkpoints\":%d,\"line_length\":%.1f,\"karts\":[", KartRaceStateName( nState ),
		flEndTime > 0.0f ? KartAgent_TimeLeft( flEndTime ) : 0.0f, pManager ? pManager->GetLaps() : 0, pManager ? pManager->GetCheckpointCount() : 0,
		( pManager && pManager->HasRacingLine() ) ? pManager->GetRacingLineLength() : 0.0f );

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CHL2MP_Player *pPlayer = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		if ( !pPlayer || !pPlayer->IsConnected() || pPlayer->IsHLTV() )
			continue;

		KartAgent_AddKart( json, pPlayer, pManager );
	}
	json.EndList( "]" );

	if ( bFull )
	{
		json.Add( ",\"items\":[" );
		KartAgent_AddEntities( json, "kart_item_box" );
		KartAgent_AddEntities( json, KART_PROJECTILE_CLASSNAMES );
		KartAgent_AddEntities( json, "kart_hazard_*" );
		json.EndList( "]" );
	}

	json.Add( "}" );
	json.Print( pszKind );
}

static void KartAgent_State_f( const CCommand &args )
{
	if ( KartAgent_CheckCaller() )
	{
		KartAgent_PrintState( args.ArgC() > 1 && !Q_stricmp( args.Arg( 1 ), "full" ), "state" );
	}
}

//-----------------------------------------------------------------------------
// kart_agent_track
//-----------------------------------------------------------------------------
static void KartAgent_Track_f( const CCommand &args )
{
	if ( !KartAgent_CheckCaller() )
		return;

	CKartRaceManager *pManager = KartRaceManager();

	CKartAgentJson json;
	json.Add( "{\"map\":" );
	json.AddString( STRING( gpGlobals->mapname ) );
	json.Add( ",\"name\":" );
	json.AddString( pManager ? pManager->GetTrackName() : "" );
	json.Add( ",\"laps\":%d,\"checkpoints\":[", pManager ? pManager->GetLaps() : 0 );
	for ( int i = 0; pManager && i < pManager->GetCheckpointCount(); i++ )
	{
		CKartCheckpoint *pCheckpoint = pManager->GetCheckpoint( i );
		if ( !pCheckpoint )
			continue;

		Vector vecMins, vecMaxs;
		pCheckpoint->CollisionProp()->WorldSpaceAABB( &vecMins, &vecMaxs );
		json.Add( "{\"index\":%d,\"origin\":", pCheckpoint->GetIndex() );
		json.AddVector( pCheckpoint->WorldSpaceCenter() );
		json.Add( ",\"mins\":" );
		json.AddVector( vecMins );
		json.Add( ",\"maxs\":" );
		json.AddVector( vecMaxs );
		json.Add( "}," );
	}
	json.EndList( "]" );

	json.Add( ",\"grid\":[" );
	for ( CBaseEntity *pEnt = gEntList.FindEntityByClassname( NULL, "kart_start" ); pEnt; pEnt = gEntList.FindEntityByClassname( pEnt, "kart_start" ) )
	{
		json.Add( "{\"grid\":%d,\"origin\":", static_cast< CKartStart * >( pEnt )->GetGrid() );
		json.AddVector( pEnt->GetAbsOrigin() );
		json.Add( ",\"yaw\":%.1f},", pEnt->GetAbsAngles().y );
	}
	json.EndList( "]" );

	// The racing line's samples: [x, y, z, distance, width, speed scale, drift hint].
	json.Add( ",\"line_length\":%.1f,\"line\":[", ( pManager && pManager->HasRacingLine() ) ? pManager->GetRacingLineLength() : 0.0f );
	if ( pManager && pManager->HasRacingLine() )
	{
		const CKartRacingLine &line = pManager->GetRacingLine();
		for ( int i = 0; i < line.GetSampleCount(); i++ )
		{
			const KartRacingLinePoint_t &point = line.GetSample( i );
			json.Add( "[%.1f,%.1f,%.1f,%.1f,%.0f,%.2f,%d],", point.pos.x, point.pos.y, point.pos.z, point.distance, point.width, point.speedScale, point.drift ? 1 : 0 );
		}
	}
	json.EndList( "]" );
	json.Add( "}" );
	json.Print( "track" );
}

//-----------------------------------------------------------------------------
// kart_agent_add, kart_agent_kick
//-----------------------------------------------------------------------------
static void KartAgent_Add_f( const CCommand &args )
{
	if ( !KartAgent_CheckCaller() )
		return;

	char szName[MAX_PLAYER_NAME_LENGTH];
	if ( args.ArgC() > 1 && args.Arg( 1 )[0] )
	{
		Q_strncpy( szName, args.Arg( 1 ), sizeof( szName ) );
	}
	else
	{
		Q_snprintf( szName, sizeof( szName ), "Agent %d", KartAgent_Count() + 1 );
	}

	// As KartBot_Add: the engine puts it in the game as a stock player before
	// it is flagged a fake client here.
	edict_t *pEdict = engine->CreateFakeClient( szName );
	CHL2MP_Player *pAgent = pEdict ? ToHL2MPPlayer( CBaseEntity::Instance( pEdict ) ) : NULL;
	if ( !pAgent )
	{
		KartAgent_Error( "can't add %s: the server is full", szName );
		return;
	}

	KartAgentSlot_t &slot = s_KartAgents[pAgent->entindex()];
	Q_memset( &slot, 0, sizeof( slot ) );
	slot.nUserID = pAgent->GetUserID();

	pAgent->AddFlag( FL_CLIENT | FL_FAKECLIENT );
	pAgent->KartBotPickLook();

	CKartAgentJson json;
	json.Add( "{\"index\":%d,\"userid\":%d,\"name\":", pAgent->entindex(), pAgent->GetUserID() );
	json.AddString( pAgent->GetPlayerName() );
	json.Add( "}" );
	json.Print( "ok added" );
}

static void KartAgent_Kick_f( const CCommand &args )
{
	if ( !KartAgent_CheckCaller() )
		return;

	const char *pszWho = args.ArgC() > 1 ? args.Arg( 1 ) : "all";
	bool bAll = !Q_stricmp( pszWho, "all" );
	CHL2MP_Player *pOne = bAll ? NULL : KartAgent_FindPlayer( pszWho );
	if ( !bAll && !pOne )
		return;

	int nKicked = 0;
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *pPlayer = UTIL_PlayerByIndex( i );
		if ( !KartAgent_IsAgent( pPlayer ) || ( !bAll && pPlayer != pOne ) )
			continue;

		engine->ServerCommand( UTIL_VarArgs( "kickid %d\n", pPlayer->GetUserID() ) );
		s_KartAgents[i].nUserID = 0;
		nKicked++;
	}

	if ( !bAll && nKicked == 0 )
	{
		KartAgent_Error( "'%s' is not an agent kart", pszWho );
		return;
	}
	KartAgent_Ok( "kicked %d", nKicked );
}

//-----------------------------------------------------------------------------
// kart_agent_input, kart_agent_ready
//-----------------------------------------------------------------------------
static bool KartAgent_ParseButtons( const char *pszButtons, int &nButtons )
{
	nButtons = 0;
	if ( KartAgent_IsNumber( pszButtons ) )
	{
		nButtons = Q_atoi( pszButtons );
		return true;
	}

	// Names joined with '+': drift+item.
	CUtlVector< char * > names;
	V_SplitString( pszButtons, "+", names );
	bool bOk = true;
	for ( int i = 0; i < names.Count(); i++ )
	{
		if ( !Q_stricmp( names[i], "drift" ) || !Q_stricmp( names[i], "hop" ) )
		{
			nButtons |= KART_AGENT_BUTTON_DRIFT;
		}
		else if ( !Q_stricmp( names[i], "item" ) )
		{
			nButtons |= KART_AGENT_BUTTON_ITEM;
		}
		else if ( !Q_stricmp( names[i], "lookback" ) )
		{
			nButtons |= KART_AGENT_BUTTON_LOOKBACK;
		}
		else if ( !Q_stricmp( names[i], "respawn" ) )
		{
			nButtons |= KART_AGENT_BUTTON_RESPAWN;
		}
		else if ( Q_stricmp( names[i], "none" ) )
		{
			bOk = false;
		}
	}
	names.PurgeAndDeleteElements();
	return bOk;
}

static void KartAgent_Input_f( const CCommand &args )
{
	if ( !KartAgent_CheckCaller() )
		return;

	if ( args.ArgC() < 5 )
	{
		KartAgent_Error( "usage: kart_agent_input <player> <throttle -1..1> <steer -1..1> <buttons> [ticks]; buttons: a number (1 drift/hop, 2 item, 4 lookback, 8 respawn) or names joined with +" );
		return;
	}

	CHL2MP_Player *pAgent = KartAgent_FindPlayer( args.Arg( 1 ) );
	if ( !pAgent )
		return;

	KartAgentSlot_t *pSlot = KartAgent_GetSlot( pAgent );
	if ( !pSlot )
	{
		KartAgent_Error( "'%s' is not an agent kart", pAgent->GetPlayerName() );
		return;
	}

	int nButtons = 0;
	if ( !KartAgent_ParseButtons( args.Arg( 4 ), nButtons ) )
	{
		KartAgent_Error( "unknown button in '%s': drift (or hop), item, lookback, respawn, none", args.Arg( 4 ) );
		return;
	}

	pSlot->flThrottle = clamp( Q_atof( args.Arg( 2 ) ), -1.0f, 1.0f );
	pSlot->flSteer = clamp( Q_atof( args.Arg( 3 ) ), -1.0f, 1.0f );
	pSlot->nButtons = nButtons;
	pSlot->nTicksLeft = clamp( args.ArgC() > 5 ? Q_atoi( args.Arg( 5 ) ) : KART_AGENT_DEFAULT_TICKS, 0, KART_AGENT_MAX_TICKS );
	pSlot->bFirstTick = true;
	KartAgent_Ok( "input %d %.2f %.2f %d %d", pAgent->entindex(), pSlot->flThrottle, pSlot->flSteer, pSlot->nButtons, pSlot->nTicksLeft );
}

static void KartAgent_Ready_f( const CCommand &args )
{
	if ( !KartAgent_CheckCaller() )
		return;

	const char *pszWho = args.ArgC() > 1 ? args.Arg( 1 ) : "all";
	bool bReady = args.ArgC() > 2 ? Q_atoi( args.Arg( 2 ) ) != 0 : true;
	bool bAll = !Q_stricmp( pszWho, "all" );
	CHL2MP_Player *pOne = bAll ? NULL : KartAgent_FindPlayer( pszWho );
	if ( !bAll && !pOne )
		return;

	int nSet = 0;
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *pPlayer = UTIL_PlayerByIndex( i );
		KartAgentSlot_t *pSlot = KartAgent_GetSlot( pPlayer );
		if ( pSlot && ( bAll || pPlayer == pOne ) )
		{
			pSlot->bReady = bReady;
			nSet++;
		}
	}

	if ( !bAll && nSet == 0 )
	{
		KartAgent_Error( "'%s' is not an agent kart", pszWho );
		return;
	}
	if ( bAll )
	{
		s_bKartAgentGo = bReady;
	}
	KartAgent_Ok( "ready %d %d", bReady ? 1 : 0, nSet );
}

//-----------------------------------------------------------------------------
// Scenario helpers. They work on any kart: agents, bots and people.
//-----------------------------------------------------------------------------
static CHL2MP_Player *KartAgent_FindKart( const char *pszWho )
{
	CHL2MP_Player *pPlayer = KartAgent_FindPlayer( pszWho );
	if ( pPlayer && ( !pPlayer->IsInKart() || !pPlayer->IsAlive() || pPlayer->IsObserver() ) )
	{
		KartAgent_Error( "'%s' is not driving a kart", pPlayer->GetPlayerName() );
		return NULL;
	}
	return pPlayer;
}

static void KartAgent_Teleport_f( const CCommand &args )
{
	if ( !KartAgent_CheckCaller() )
		return;

	if ( args.ArgC() < 6 )
	{
		KartAgent_Error( "usage: kart_agent_teleport <player> x y z yaw [speed]" );
		return;
	}

	CHL2MP_Player *pKart = KartAgent_FindKart( args.Arg( 1 ) );
	if ( !pKart )
		return;

	Vector vecOrigin( Q_atof( args.Arg( 2 ) ), Q_atof( args.Arg( 3 ) ), Q_atof( args.Arg( 4 ) ) );
	float flYaw = Q_atof( args.Arg( 5 ) );
	float flSpeed = args.ArgC() > 6 ? Q_atof( args.Arg( 6 ) ) : 0.0f;

	pKart->KartTeleport( vecOrigin, flYaw );
	pKart->KartSetSpeed( flSpeed );
	KartAgent_Ok( "teleport %d", pKart->entindex() );
}

static void KartAgent_Give_f( const CCommand &args )
{
	if ( !KartAgent_CheckCaller() )
		return;

	if ( args.ArgC() < 3 )
	{
		KartAgent_Error( "usage: kart_agent_give <player> <item|none> [uses]" );
		return;
	}

	CHL2MP_Player *pKart = KartAgent_FindKart( args.Arg( 1 ) );
	if ( !pKart )
		return;

	int item = KartItem_FromName( args.Arg( 2 ) );
	if ( item == KART_ITEM_COUNT )
	{
		KartAgent_Error( "no item '%s'", args.Arg( 2 ) );
		return;
	}

	if ( item == KART_ITEM_NONE )
	{
		pKart->KartClearItem();
	}
	else
	{
		// No roulette: it can be used on the next tick.
		pKart->KartGiveItem( item, args.ArgC() > 3 ? MAX( Q_atoi( args.Arg( 3 ) ), 1 ) : 1, 0.0f );
	}
	KartAgent_Ok( "give %d %s %d", pKart->entindex(), KartItem_GetName( pKart->GetKartItem() ), pKart->GetKartItemCount() );
}

static void KartAgent_Hit_f( const CCommand &args )
{
	if ( !KartAgent_CheckCaller() )
		return;

	bool bSpin = args.ArgC() > 2 && !Q_stricmp( args.Arg( 2 ), "spin" );
	if ( args.ArgC() < 3 || ( !bSpin && Q_stricmp( args.Arg( 2 ), "stun" ) ) )
	{
		KartAgent_Error( "usage: kart_agent_hit <player> spin|stun" );
		return;
	}

	CHL2MP_Player *pKart = KartAgent_FindKart( args.Arg( 1 ) );
	if ( !pKart )
		return;

	if ( !pKart->KartApplyHit( bSpin ? KART_HIT_SPINOUT : KART_HIT_STUN, NULL ) )
	{
		KartAgent_Error( "'%s' can't be hit now (immune, frozen or shielded)", pKart->GetPlayerName() );
		return;
	}
	KartAgent_Ok( "hit %d %s", pKart->entindex(), bSpin ? "spin" : "stun" );
}

static void KartAgent_Checkpoint_f( const CCommand &args )
{
	if ( !KartAgent_CheckCaller() )
		return;

	if ( args.ArgC() < 4 )
	{
		KartAgent_Error( "usage: kart_agent_checkpoint <player> <lap> <checkpoint>: on that lap, having last hit that checkpoint (0: the line)" );
		return;
	}

	CHL2MP_Player *pKart = KartAgent_FindKart( args.Arg( 1 ) );
	if ( !pKart )
		return;

	CKartRaceManager *pManager = KartRaceManager();
	if ( !pManager || !pManager->SetKartRaceProgress( pKart, Q_atoi( args.Arg( 2 ) ), Q_atoi( args.Arg( 3 ) ) ) )
	{
		KartAgent_Error( "no checkpoint %s on this map's route", args.Arg( 3 ) );
		return;
	}
	KartAgent_Ok( "checkpoint %d lap %d next %d", pKart->entindex(), pKart->GetKartLap(), pKart->GetKartNextCheckpoint() );
}

//-----------------------------------------------------------------------------
// kart_agent_step, kart_agent_pause
//-----------------------------------------------------------------------------
static void KartAgent_Step_f( const CCommand &args )
{
	if ( !KartAgent_CheckCaller() )
		return;

	int nTicks = args.ArgC() > 1 ? Q_atoi( args.Arg( 1 ) ) : 0;
	if ( nTicks < 1 )
	{
		KartAgent_Error( "usage: kart_agent_step <ticks> [full]" );
		return;
	}

	bool bFull = args.ArgC() > 2 && !Q_stricmp( args.Arg( 2 ), "full" );
	if ( !g_KartAgentSystem.Step( nTicks, bFull ) )
	{
		// "wait" holds the rest of the command buffer back until the next frame.
		engine->ServerCommand( UTIL_VarArgs( "wait;kart_agent_step %d%s\n", nTicks, bFull ? " full" : "" ) );
		return;
	}
	KartAgent_Ok( "step %d from %d", nTicks, gpGlobals->tickcount );
}

static void KartAgent_Pause_f( const CCommand &args )
{
	if ( !KartAgent_CheckCaller() )
		return;

	if ( args.ArgC() < 2 )
	{
		KartAgent_Error( "usage: kart_agent_pause <0|1>" );
		return;
	}

	g_KartAgentSystem.SetFrozen( Q_atoi( args.Arg( 1 ) ) != 0 );
	KartAgent_Ok( "paused %d at %d", g_KartAgentSystem.IsFrozen() ? 1 : 0, gpGlobals->tickcount );
}

// Sent by the freeze to itself, a server frame or more later.
static void KartAgent_Settle_f( const CCommand &args )
{
	if ( KartAgent_CheckCaller() )
	{
		g_KartAgentSystem.Settle();
	}
}

//-----------------------------------------------------------------------------
// The commands are created here and not as globals, so a server without
// -kartagent doesn't have them at all.
//-----------------------------------------------------------------------------
bool CKartAgentSystem::Init( void )
{
	if ( !KartAgent_IsEnabled() )
		return true;

	new ConCommand( "kart_agent_state", KartAgent_State_f, "Print the race as one line of JSON: kart_agent_state [full] (full adds item boxes and loose items).", FCVAR_GAMEDLL );
	new ConCommand( "kart_agent_track", KartAgent_Track_f, "Print the map's checkpoints, grid and racing line as one line of JSON.", FCVAR_GAMEDLL );
	new ConCommand( "kart_agent_add", KartAgent_Add_f, "Add an agent kart, driven by kart_agent_input: kart_agent_add [name].", FCVAR_GAMEDLL );
	new ConCommand( "kart_agent_kick", KartAgent_Kick_f, "Kick agent karts: kart_agent_kick [player|all].", FCVAR_GAMEDLL );
	new ConCommand( "kart_agent_input", KartAgent_Input_f, "Drive an agent kart: kart_agent_input <player> <throttle -1..1> <steer -1..1> <buttons> [ticks]. Neutral again after ticks.", FCVAR_GAMEDLL );
	new ConCommand( "kart_agent_ready", KartAgent_Ready_f, "Agent karts hold the grid until they are ready: kart_agent_ready [player|all] [0|1].", FCVAR_GAMEDLL );
	new ConCommand( "kart_agent_teleport", KartAgent_Teleport_f, "Move a kart: kart_agent_teleport <player> x y z yaw [speed].", FCVAR_GAMEDLL );
	new ConCommand( "kart_agent_give", KartAgent_Give_f, "Give a kart an item, without the roulette: kart_agent_give <player> <item|none> [uses].", FCVAR_GAMEDLL );
	new ConCommand( "kart_agent_hit", KartAgent_Hit_f, "Hit a kart as an item would: kart_agent_hit <player> spin|stun.", FCVAR_GAMEDLL );
	new ConCommand( "kart_agent_checkpoint", KartAgent_Checkpoint_f, "Set a kart's race progress: kart_agent_checkpoint <player> <lap> <checkpoint last hit>.", FCVAR_GAMEDLL );
	new ConCommand( "kart_agent_step", KartAgent_Step_f, "Run exactly this many ticks, freeze the game and print the state: kart_agent_step <ticks> [full].", FCVAR_GAMEDLL );
	new ConCommand( "kart_agent_pause", KartAgent_Pause_f, "Freeze the game or let it run again: kart_agent_pause <0|1>.", FCVAR_GAMEDLL );
	new ConCommand( "kart_agent_settle", KartAgent_Settle_f, "Part of kart_agent_pause and kart_agent_step: not for scripts.", FCVAR_GAMEDLL | FCVAR_HIDDEN );
	s_pKartAgentHold = new ConVar( "kart_agent_hold", "0", FCVAR_GAMEDLL, "1: a race doesn't leave waiting until kart_agent_ready all, so a script can fill and line up the grid first." );
	s_pKartAgentStepBatch = new ConVar( "kart_agent_step_batch", "16", FCVAR_GAMEDLL, "Most ticks kart_agent_step runs in one server frame.", true, 1, true, 64 );

	Msg( KART_AGENT_PREFIX "ok enabled\n" );
	return true;
}
