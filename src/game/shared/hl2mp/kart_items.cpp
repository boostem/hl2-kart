//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Kart item system. See kart_items.h.
//
//=============================================================================//

#include "cbase.h"
#include "kart_items.h"
#include "in_buttons.h"

#ifdef GAME_DLL
#include "hl2mp_player.h"
#include "kart_hazards.h"
#include "kart_proj_hubcap.h"
#include "kart_proj_seeker.h"
#include "ilagcompensationmanager.h"
#include "inetchannelinfo.h"
#include "tier1/fmtstr.h"
#include "tier1/utlbuffer.h"
#include "filesystem.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifdef GAME_DLL
static bool KartItemUse_Nitro( CHL2MP_Player *pPlayer, bool bBackward );
static bool KartItemUse_Hubcap( CHL2MP_Player *pPlayer, bool bBackward );
static bool KartItemUse_Seeker( CHL2MP_Player *pPlayer, bool bBackward );
static bool KartItemUse_Buffer( CHL2MP_Player *pPlayer, bool bBackward );
#define KART_ITEM_USE( fn )	, fn
#else
#define KART_ITEM_USE( fn )
#endif

// ##################################################################################
//	>> Item table
// ##################################################################################
// Weights by bucket: the leader gets defensive and weak items, the back of the
// pack the strong ones. These are the built-in fallback: the server reads the
// weights from scripts/kart_items.txt, which is where to tune them
// (docs/item-odds.md).
//
// Models: original, built in Blender (assets_src/items/, see
// docs/modeling-guide.md). The none row holds the item box's.
const KartItemInfo_t g_KartItems[KART_ITEM_COUNT] =
{
	//	name			display name	model										backward	weight: leader front middle back	count: leader front middle back
	{ "none",			"None",			"models/kart/items/item_box.mdl",			false,		{  0,  0,  0,  0 },					{ 0, 0, 0, 0 }	KART_ITEM_USE( NULL ) },
	{ "hubcap",			"Hubcap",		"models/kart/items/hubcap.mdl",				true,		{ 30, 35, 35, 10 },					{ 1, 1, 1, 1 }	KART_ITEM_USE( KartItemUse_Hubcap ) },
	{ "oil_slick",		"Oil Slick",	"models/kart/items/oil_slick.mdl",			true,		{ 45, 25, 10,  5 },					{ 1, 1, 1, 1 }	KART_ITEM_USE( KartItemUse_Oil ) },
	{ "nitro_can",		"Nitro Can",	"models/kart/items/nitro_can.mdl",			false,		{  0, 15, 25, 35 },					{ 1, 1, 2, 3 }	KART_ITEM_USE( KartItemUse_Nitro ) },
	{ "seeker",			"Seeker",		"models/kart/items/seeker.mdl",				false,		{  0, 10, 25, 40 },					{ 1, 1, 1, 1 }	KART_ITEM_USE( KartItemUse_Seeker ) },
	{ "buffer",			"Buffer",		"models/kart/items/buffer.mdl",				false,		{ 25, 15,  5, 10 },					{ 1, 1, 1, 1 }	KART_ITEM_USE( KartItemUse_Buffer ) },
};

COMPILE_TIME_ASSERT( KART_ITEM_COUNT <= ( 1 << KART_NET_ITEM_BITS ) );

static const char *s_pszBucketNames[KART_ITEM_BUCKET_COUNT] =
{
	"leader",
	"front",
	"middle",
	"back",
};

bool KartItem_IsValid( int item )
{
	return item > KART_ITEM_NONE && item < KART_ITEM_COUNT;
}

const char *KartItem_GetName( int item )
{
	if ( item < KART_ITEM_NONE || item >= KART_ITEM_COUNT )
		return "?";

	return g_KartItems[item].pszName;
}

const char *KartItem_GetDisplayName( int item )
{
	if ( item < KART_ITEM_NONE || item >= KART_ITEM_COUNT )
		return "?";

	return g_KartItems[item].pszDisplayName;
}

const char *KartItem_GetModel( int item )
{
	if ( item < KART_ITEM_NONE || item >= KART_ITEM_COUNT )
		return g_KartItems[KART_ITEM_NONE].pszModel;

	return g_KartItems[item].pszModel;
}

int KartItem_FromName( const char *pszName )
{
	if ( !pszName || !pszName[0] )
		return KART_ITEM_COUNT;

	for ( int i = 0; i < KART_ITEM_COUNT; i++ )
	{
		if ( !Q_stricmp( pszName, g_KartItems[i].pszName ) )
			return i;
	}

	// A number, as kart_item_dump lists them.
	char *pszEnd = NULL;
	long item = strtol( pszName, &pszEnd, 10 );
	if ( pszEnd && *pszEnd == '\0' && item >= KART_ITEM_NONE && item < KART_ITEM_COUNT )
		return (int)item;

	return KART_ITEM_COUNT;
}

int KartItem_GetBucket( int nPosition, int nRacers )
{
	if ( nPosition <= 0 || nRacers < 2 )
		return KART_ITEM_BUCKET_UNIFORM;

	if ( nPosition == 1 )
		return KART_ITEM_BUCKET_LEADER;

	// The rest split in thirds by how far back they are: ceil( 3 * ( pos - 1 ) / ( racers - 1 ) ),
	// so last place is always in the back bucket.
	nPosition = MIN( nPosition, nRacers );
	int nThirds = KART_ITEM_BUCKET_COUNT - 1;
	int bucket = ( nThirds * ( nPosition - 1 ) + ( nRacers - 1 ) - 1 ) / ( nRacers - 1 );
	return clamp( bucket, (int)KART_ITEM_BUCKET_FRONT, (int)KART_ITEM_BUCKET_BACK );
}

const char *KartItem_GetBucketName( int bucket )
{
	if ( bucket < 0 || bucket >= KART_ITEM_BUCKET_COUNT )
		return "uniform";

	return s_pszBucketNames[bucket];
}

bool KartItem_ReadUseInput( int nButtons, int nButtonsPressed, bool &bBackward )
{
	bBackward = false;

	if ( nButtonsPressed & IN_ATTACK2 )
	{
		bBackward = true;
		return true;
	}

	if ( nButtonsPressed & IN_ATTACK )
	{
		bBackward = ( nButtons & IN_BACK ) != 0;
		return true;
	}

	return false;
}

#ifdef GAME_DLL
// ##################################################################################
//	>> Server: box hooks, item uses and commands
// ##################################################################################
extern ConVar kart_debug_server;

ConVar kart_items_enabled( "kart_items_enabled", "1", FCVAR_NOTIFY, "Item boxes give karts items, and karts can use them." );
ConVar kart_item_roulette_time( "kart_item_roulette_time", "1.5", 0, "Seconds the item roulette spins after a box is taken before the item can be used.", true, 0.0f, true, 10.0f );

ConVar kart_nitro_duration( "kart_nitro_duration", "1.2", FCVAR_NOTIFY, "Seconds of boost per Nitro Can charge.", true, 0.0f, true, 10.0f );
ConVar kart_nitro_scale( "kart_nitro_scale", "1.5", FCVAR_NOTIFY, "Speed scale of the Nitro Can boost.", true, 1.0f, true, 5.0f );

#define KART_NITRO_CAN_BACK		48.0f	// the spent can starts this far behind the kart's origin
#define KART_NITRO_CAN_HEIGHT	24.0f	// and this high
#define KART_NITRO_CAN_TOSS		150.0f	// thrown back and up this fast, on top of half the kart's speed
#define KART_NITRO_CAN_LIFE		2.0f	// seconds before it fades out

// Nitro Can: an instant boost, one per charge. Not while stunned: a hit stops
// any boost, so the charge is kept for when control comes back.
static bool KartItemUse_Nitro( CHL2MP_Player *pPlayer, bool bBackward )
{
	if ( pPlayer->IsKartHit() )
		return false;

	pPlayer->KartGiveBoost( kart_nitro_duration.GetFloat(), kart_nitro_scale.GetFloat() );
	pPlayer->EmitSound( "Kart.Nitro" );

	// The spent can is tossed off the back: a client-side gib that tumbles,
	// bounces off the world and fades out.
	int nModel = modelinfo->GetModelIndex( KartItem_GetModel( KART_ITEM_NITRO_CAN ) );
	if ( nModel > 0 )
	{
		QAngle angKart( 0.0f, pPlayer->GetKartYaw(), 0.0f );
		Vector vecForward, vecRight;
		AngleVectors( angKart, &vecForward, &vecRight, NULL );
		Vector vecPos = pPlayer->GetAbsOrigin() - vecForward * KART_NITRO_CAN_BACK + Vector( 0, 0, KART_NITRO_CAN_HEIGHT );
		Vector vecVel = pPlayer->GetAbsVelocity() * 0.5f - vecForward * KART_NITRO_CAN_TOSS + vecRight * RandomFloat( -60.0f, 60.0f ) + Vector( 0, 0, KART_NITRO_CAN_TOSS );
		CPVSFilter filter( vecPos );
		te->BreakModel( filter, 0.0f, vecPos, angKart, vec3_origin, vecVel, nModel, 40, 1, KART_NITRO_CAN_LIFE, BREAK_METAL );
	}
	return true;
}

// Hubcap: thrown along the kart's heading, see kart_proj_hubcap.
static bool KartItemUse_Hubcap( CHL2MP_Player *pPlayer, bool bBackward )
{
	return CKartProjHubcap::Throw( pPlayer, bBackward );
}

// Seeker: chases the kart ahead along the track, see kart_proj_seeker.
static bool KartItemUse_Seeker( CHL2MP_Player *pPlayer, bool bBackward )
{
	return CKartProjSeeker::Launch( pPlayer );
}

ConVar kart_buffer_time( "kart_buffer_time", "8", FCVAR_NOTIFY, "Seconds a Buffer shield lasts if nothing hits it.", true, 0.1f, true, 60.0f );

// Buffer: a shield that takes the next hit (CHL2MP_Player::KartApplyHit).
static bool KartItemUse_Buffer( CHL2MP_Player *pPlayer, bool bBackward )
{
	pPlayer->KartRaiseBuffer( kart_buffer_time.GetFloat() );
	return true;
}

bool KartPlayerHasItem( CHL2MP_Player *pPlayer )
{
	// Also true while the roulette spins: the item is already decided.
	return pPlayer->GetKartItem() != KART_ITEM_NONE;
}

// Race position and the number of karts racing, for the pick weights.
static int KartItem_GetPlayerBucket( CHL2MP_Player *pPlayer )
{
	int nRacers = 0;
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CHL2MP_Player *pOther = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		if ( pOther && pOther->IsInKart() && pOther->GetKartRacePosition() > 0 )
		{
			nRacers++;
		}
	}

	return KartItem_GetBucket( pPlayer->GetKartRacePosition(), nRacers );
}

void KartGiveRandomItem( CHL2MP_Player *pPlayer )
{
	if ( !kart_items_enabled.GetBool() )
		return;

	int bucket = KartItem_GetPlayerBucket( pPlayer );
	int item = KartItem_PickRandom( bucket );
	int nCount = ( bucket >= 0 ) ? g_KartItems[item].nCount[bucket] : 1;

	if ( kart_debug_server.GetBool() )
	{
		Msg( "[kart] %s (position %d, %s) rolled %s x%d\n", pPlayer->GetPlayerName(), pPlayer->GetKartRacePosition(), KartItem_GetBucketName( bucket ), KartItem_GetName( item ), nCount );
	}

	pPlayer->KartGiveItem( item, nCount, kart_item_roulette_time.GetFloat() );
}

// ##################################################################################
//	>> Lag compensation for projectile items
// ##################################################################################
extern ConVar sv_maxunlag;

ConVar kart_proj_lag_max( "kart_proj_lag_max", "0.25", FCVAR_NOTIFY, "Most latency, in seconds, projectile items make up for: how far a new projectile catches up against the karts its thrower saw, and the latency kart_proj_lag_slop counts.", true, 0.0f, true, 1.0f );
ConVar kart_proj_lag_slop( "kart_proj_lag_slop", "200", FCVAR_NOTIFY, "Extra reach of projectile items against a kart, in units per second of that kart's latency (up to kart_proj_lag_max).", true, 0.0f, true, 2000.0f );

float KartProj_GetCatchUpTime( CHL2MP_Player *pThrower )
{
	// Not rewound: a bot, cl_lagcompensation 0, sv_unlag 0 or a single player game.
	CUserCmd *pCmd = pThrower->GetCurrentCommand();
	if ( !pCmd || !lagcompensation->IsCurrentlyDoingLagCompensation() )
		return 0.0f;

	// The tick CLagCompensationManager::StartLagCompensation rewound the others to.
	float flCorrect = 0.0f;
	INetChannelInfo *nci = engine->GetPlayerNetInfo( pThrower->entindex() );
	if ( nci )
	{
		flCorrect += nci->GetLatency( FLOW_OUTGOING );
	}

	int nLerpTicks = TIME_TO_TICKS( pThrower->m_fLerpTime );
	flCorrect += TICKS_TO_TIME( nLerpTicks );
	flCorrect = clamp( flCorrect, 0.0f, sv_maxunlag.GetFloat() );

	int nTargetTick = pCmd->tick_count - nLerpTicks;
	if ( fabs( flCorrect - TICKS_TO_TIME( gpGlobals->tickcount - nTargetTick ) ) > 0.2f )
	{
		nTargetTick = gpGlobals->tickcount - TIME_TO_TICKS( flCorrect );
	}

	float flRewind = TICKS_TO_TIME( gpGlobals->tickcount - nTargetTick );
	return clamp( flRewind, 0.0f, MIN( kart_proj_lag_max.GetFloat(), sv_maxunlag.GetFloat() ) );
}

float KartProj_GetLagSlop( CHL2MP_Player *pTarget )
{
	if ( pTarget->IsBot() )
		return 0.0f;

	INetChannelInfo *nci = engine->GetPlayerNetInfo( pTarget->entindex() );
	if ( !nci )
		return 0.0f;

	float flLatency = clamp( nci->GetLatency( FLOW_OUTGOING ), 0.0f, kart_proj_lag_max.GetFloat() );
	return kart_proj_lag_slop.GetFloat() * flLatency;
}

// ##################################################################################
//	>> Pick weights
// ##################################################################################
#define KART_ITEM_SCRIPT		"scripts/kart_items.txt"
#define KART_ITEM_SCRIPT_ROOT	"KartItems"
#define KART_ITEM_MAX_WEIGHT	100000	// keeps a bucket's total well inside an int

typedef int KartItemWeights_t[KART_ITEM_COUNT][KART_ITEM_BUCKET_COUNT];

static KartItemWeights_t s_nItemWeights;
static bool s_bItemWeightsFromScript = false;

static void KartItem_GetDefaultWeights( KartItemWeights_t weights )
{
	for ( int i = 0; i < KART_ITEM_COUNT; i++ )
	{
		V_memcpy( weights[i], g_KartItems[i].nDefaultWeight, sizeof( weights[i] ) );
	}
}

// KeyValues accepts a truncated or unbalanced file and keeps what it could
// read, so check the braces and quotes first. #include and #base are refused:
// the file stands alone.
static bool KartItem_CheckScriptSyntax( const char *pText, char *pszError, int nErrorSize )
{
	int nDepth = 0;
	const char *p = pText;
	while ( *p )
	{
		if ( V_isspace( (unsigned char)*p ) )
		{
			p++;
		}
		else if ( p[0] == '/' && p[1] == '/' )
		{
			while ( *p && *p != '\n' )
				p++;
		}
		else if ( *p == '{' )
		{
			nDepth++;
			p++;
		}
		else if ( *p == '}' )
		{
			if ( --nDepth < 0 )
			{
				V_strncpy( pszError, "a '}' without a '{'", nErrorSize );
				return false;
			}
			p++;
		}
		else if ( *p == '"' )
		{
			p = strchr( p + 1, '"' );
			if ( !p )
			{
				V_strncpy( pszError, "a quote is never closed", nErrorSize );
				return false;
			}
			p++;
		}
		else
		{
			if ( *p == '#' )
			{
				V_strncpy( pszError, "#include and #base are not supported", nErrorSize );
				return false;
			}
			while ( *p && !V_isspace( (unsigned char)*p ) && *p != '{' && *p != '}' && *p != '"' )
				p++;
		}
	}

	if ( nDepth != 0 )
	{
		V_strncpy( pszError, "a '{' is never closed", nErrorSize );
		return false;
	}
	return true;
}

// Every item needs a weight for every bucket, once, and every bucket something
// to pick.
static bool KartItem_ParseWeights( KeyValues *pRoot, KartItemWeights_t weights, char *pszError, int nErrorSize )
{
	if ( V_stricmp( pRoot->GetName(), KART_ITEM_SCRIPT_ROOT ) || pRoot->GetNextKey() )
	{
		V_snprintf( pszError, nErrorSize, "expected a single \"%s\" block", KART_ITEM_SCRIPT_ROOT );
		return false;
	}

	bool bSet[KART_ITEM_COUNT][KART_ITEM_BUCKET_COUNT] = {};
	for ( KeyValues *pItem = pRoot->GetFirstSubKey(); pItem; pItem = pItem->GetNextKey() )
	{
		int item = KART_ITEM_NONE + 1;
		while ( item < KART_ITEM_COUNT && V_stricmp( pItem->GetName(), g_KartItems[item].pszName ) )
		{
			item++;
		}
		if ( item == KART_ITEM_COUNT )
		{
			V_snprintf( pszError, nErrorSize, "unknown item \"%s\"", pItem->GetName() );
			return false;
		}

		for ( KeyValues *pWeight = pItem->GetFirstSubKey(); pWeight; pWeight = pWeight->GetNextKey() )
		{
			int bucket = 0;
			while ( bucket < KART_ITEM_BUCKET_COUNT && V_stricmp( pWeight->GetName(), s_pszBucketNames[bucket] ) )
			{
				bucket++;
			}
			if ( bucket == KART_ITEM_BUCKET_COUNT )
			{
				V_snprintf( pszError, nErrorSize, "\"%s\": unknown band \"%s\"", g_KartItems[item].pszName, pWeight->GetName() );
				return false;
			}
			if ( bSet[item][bucket] )
			{
				V_snprintf( pszError, nErrorSize, "\"%s\": \"%s\" is given twice", g_KartItems[item].pszName, s_pszBucketNames[bucket] );
				return false;
			}

			const char *pszValue = pWeight->GetFirstSubKey() ? "" : pWeight->GetString();
			char *pszEnd = NULL;
			long nWeight = strtol( pszValue, &pszEnd, 10 );
			if ( !pszValue[0] || *pszEnd != '\0' || nWeight < 0 || nWeight > KART_ITEM_MAX_WEIGHT )
			{
				V_snprintf( pszError, nErrorSize, "\"%s\" \"%s\": the weight must be a whole number from 0 to %d", g_KartItems[item].pszName, s_pszBucketNames[bucket], KART_ITEM_MAX_WEIGHT );
				return false;
			}

			weights[item][bucket] = (int)nWeight;
			bSet[item][bucket] = true;
		}
	}

	for ( int bucket = 0; bucket < KART_ITEM_BUCKET_COUNT; bucket++ )
	{
		int nTotal = 0;
		for ( int i = KART_ITEM_NONE + 1; i < KART_ITEM_COUNT; i++ )
		{
			if ( !bSet[i][bucket] )
			{
				V_snprintf( pszError, nErrorSize, "\"%s\" has no \"%s\" weight", g_KartItems[i].pszName, s_pszBucketNames[bucket] );
				return false;
			}
			nTotal += weights[i][bucket];
		}
		if ( nTotal == 0 )
		{
			V_snprintf( pszError, nErrorSize, "every \"%s\" weight is 0", s_pszBucketNames[bucket] );
			return false;
		}
	}

	return true;
}

static bool KartItem_ReadScript( KartItemWeights_t weights, char *pszError, int nErrorSize )
{
	CUtlBuffer buf( 0, 0, CUtlBuffer::TEXT_BUFFER );
	if ( !filesystem->ReadFile( KART_ITEM_SCRIPT, "MOD", buf ) )
	{
		V_strncpy( pszError, "the file is missing", nErrorSize );
		return false;
	}
	buf.PutChar( '\0' );

	const char *pText = (const char *)buf.Base();
	if ( !V_strncmp( pText, "\xEF\xBB\xBF", 3 ) )	// UTF-8 byte order mark, from Windows editors
		pText += 3;

	if ( !KartItem_CheckScriptSyntax( pText, pszError, nErrorSize ) )
		return false;

	KeyValues::AutoDelete pRoot( "" );
	if ( !pRoot->LoadFromBuffer( KART_ITEM_SCRIPT, pText ) )
	{
		V_strncpy( pszError, "it is not a KeyValues file", nErrorSize );
		return false;
	}

	return KartItem_ParseWeights( pRoot, weights, pszError, nErrorSize );
}

static void KartItem_LoadWeights()
{
	KartItemWeights_t weights = {};
	char szError[256];
	s_bItemWeightsFromScript = KartItem_ReadScript( weights, szError, sizeof( szError ) );
	if ( !s_bItemWeightsFromScript )
	{
		Warning( "[kart] %s: %s. Using the built-in item odds.\n", KART_ITEM_SCRIPT, szError );
		KartItem_GetDefaultWeights( weights );
	}
	V_memcpy( s_nItemWeights, weights, sizeof( s_nItemWeights ) );
}

class CKartItemSystem : public CAutoGameSystem
{
public:
	CKartItemSystem() : CAutoGameSystem( "CKartItemSystem" ) {}

	virtual bool Init()
	{
		KartItem_GetDefaultWeights( s_nItemWeights );
		return true;
	}

	virtual void LevelInitPreEntity()
	{
		KartItem_LoadWeights();
	}
};

static CKartItemSystem s_KartItemSystem;

int KartItem_GetBucketWeight( int bucket )
{
	if ( bucket < 0 || bucket >= KART_ITEM_BUCKET_COUNT )
		return 0;

	int nTotal = 0;
	for ( int i = KART_ITEM_NONE + 1; i < KART_ITEM_COUNT; i++ )
	{
		nTotal += s_nItemWeights[i][bucket];
	}
	return nTotal;
}

int KartItem_PickRandom( int bucket )
{
	int nTotal = KartItem_GetBucketWeight( bucket );
	if ( nTotal <= 0 )
		return RandomInt( KART_ITEM_NONE + 1, KART_ITEM_COUNT - 1 );

	int nRoll = RandomInt( 0, nTotal - 1 );
	for ( int i = KART_ITEM_NONE + 1; i < KART_ITEM_COUNT; i++ )
	{
		nRoll -= s_nItemWeights[i][bucket];
		if ( nRoll < 0 )
			return i;
	}

	return KART_ITEM_COUNT - 1;
}

CON_COMMAND_F( kart_items_reload, "Re-read the item odds from scripts/kart_items.txt. sv_cheats only.", FCVAR_CHEAT )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	if ( !sv_cheats || !sv_cheats->GetBool() )
	{
		Warning( "[kart] kart_items_reload needs sv_cheats 1.\n" );
		return;
	}

	KartItem_LoadWeights();
	if ( s_bItemWeightsFromScript )
	{
		Msg( "[kart] Item odds reloaded from %s.\n", KART_ITEM_SCRIPT );
	}
}

// ##################################################################################
//	>> kart_item_dump
// ##################################################################################
CON_COMMAND( kart_item_dump, "Print the kart item table: each item's weight and uses by race position bucket, and every kart's held item." )
{
	// Listen server host or rcon only: it prints to the server console.
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	Msg( "[kart] Items (%s), roulette %.2fs, odds from %s. Weight%% (uses) by bucket:\n", kart_items_enabled.GetBool() ? "enabled" : "disabled", kart_item_roulette_time.GetFloat(),
		s_bItemWeightsFromScript ? KART_ITEM_SCRIPT : "the built-in table" );

	CUtlString line;
	line.Format( "  %2s  %-10s %-8s", "#", "name", "backward" );
	for ( int bucket = 0; bucket < KART_ITEM_BUCKET_COUNT; bucket++ )
	{
		line.Append( CFmtStr( " %14s", KartItem_GetBucketName( bucket ) ) );
	}
	Msg( "%s\n", line.Get() );

	for ( int i = KART_ITEM_NONE + 1; i < KART_ITEM_COUNT; i++ )
	{
		const KartItemInfo_t &info = g_KartItems[i];
		line.Format( "  %2d  %-10s %-8s", i, info.pszName, info.bBackward ? "yes" : "no" );
		for ( int bucket = 0; bucket < KART_ITEM_BUCKET_COUNT; bucket++ )
		{
			int nTotal = KartItem_GetBucketWeight( bucket );
			float flPercent = nTotal > 0 ? 100.0f * s_nItemWeights[i][bucket] / nTotal : 0.0f;
			line.Append( CFmtStr( " %3d %5.1f%% (%d)", s_nItemWeights[i][bucket], flPercent, info.nCount[bucket] ) );
		}
		Msg( "%s\n", line.Get() );
	}

	Msg( "  Buckets: 1st is the leader; the rest split in thirds front/middle/back, last place always back.\n" );
	Msg( "  Uniform (%.1f%% each, 1 use) when the position is unknown or fewer than 2 karts race.\n", 100.0f / ( KART_ITEM_COUNT - 1 ) );

	Msg( "[kart] Karts:\n" );
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CHL2MP_Player *pPlayer = ToHL2MPPlayer( UTIL_PlayerByIndex( i ) );
		if ( !pPlayer || !pPlayer->IsInKart() )
			continue;

		float flRoulette = MAX( 0.0f, pPlayer->GetKartRouletteEnd() - gpGlobals->curtime );
		Msg( "  %-24s position %2d (%-7s) item %-10s x%d  roulette %.2fs\n", pPlayer->GetPlayerName(), pPlayer->GetKartRacePosition(),
			KartItem_GetBucketName( KartItem_GetPlayerBucket( pPlayer ) ), KartItem_GetName( pPlayer->GetKartItem() ), pPlayer->GetKartItemCount(), flRoulette );
	}
}

// ##################################################################################
//	>> kart_give_item
// ##################################################################################
static int KartGiveItemAutocomplete( const char *pszPartial, char commands[COMMAND_COMPLETION_MAXITEMS][COMMAND_COMPLETION_ITEM_LENGTH] )
{
	const char *pszCommand = "kart_give_item";
	const char *pszArg = Q_strstr( pszPartial, " " );
	pszArg = pszArg ? pszArg + 1 : "";
	int nArgLen = Q_strlen( pszArg );

	int nMatches = 0;
	for ( int i = 0; i < KART_ITEM_COUNT && nMatches < COMMAND_COMPLETION_MAXITEMS; i++ )
	{
		if ( !Q_strnicmp( g_KartItems[i].pszName, pszArg, nArgLen ) )
		{
			Q_snprintf( commands[nMatches++], COMMAND_COMPLETION_ITEM_LENGTH, "%s %s", pszCommand, g_KartItems[i].pszName );
		}
	}
	return nMatches;
}

CON_COMMAND_F_COMPLETION( kart_give_item, "Give your kart an item, without the roulette: kart_give_item <name|number> [uses]. 'none' clears it. sv_cheats only.", FCVAR_CHEAT, KartGiveItemAutocomplete )
{
	if ( !sv_cheats || !sv_cheats->GetBool() )
	{
		Warning( "[kart] kart_give_item needs sv_cheats 1.\n" );
		return;
	}

	CHL2MP_Player *pPlayer = ToHL2MPPlayer( UTIL_GetCommandClient() );
	if ( !pPlayer )
	{
		Warning( "[kart] kart_give_item: run it as a player.\n" );
		return;
	}

	// Replies go to the player's own console, which isn't the server's on a
	// dedicated server.
	if ( args.ArgC() < 2 )
	{
		CUtlString usage( "Usage: kart_give_item <name|number> [uses]. Items:" );
		for ( int i = 0; i < KART_ITEM_COUNT; i++ )
		{
			usage.Append( CFmtStr( " %s", g_KartItems[i].pszName ) );
		}
		usage.Append( "\n" );
		ClientPrint( pPlayer, HUD_PRINTCONSOLE, usage.Get() );
		return;
	}

	int item = KartItem_FromName( args.Arg( 1 ) );
	if ( item == KART_ITEM_COUNT )
	{
		ClientPrint( pPlayer, HUD_PRINTCONSOLE, CFmtStr( "[kart] Unknown item '%s'; the usage (kart_give_item alone) lists them.\n", args.Arg( 1 ) ) );
		return;
	}

	if ( !pPlayer->IsInKart() )
	{
		ClientPrint( pPlayer, HUD_PRINTCONSOLE, CFmtStr( "[kart] %s is not in a kart.\n", pPlayer->GetPlayerName() ) );
		return;
	}

	if ( item == KART_ITEM_NONE )
	{
		pPlayer->KartClearItem();
		ClientPrint( pPlayer, HUD_PRINTCONSOLE, CFmtStr( "[kart] %s: item cleared\n", pPlayer->GetPlayerName() ) );
		return;
	}

	int nCount = args.ArgC() >= 3 ? atoi( args.Arg( 2 ) ) : 1;
	pPlayer->KartGiveItem( item, nCount, 0.0f );
	ClientPrint( pPlayer, HUD_PRINTCONSOLE, CFmtStr( "[kart] %s: given %s x%d\n", pPlayer->GetPlayerName(), KartItem_GetName( item ), pPlayer->GetKartItemCount() ) );
}
#endif // GAME_DLL
