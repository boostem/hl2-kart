//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Kart race music, played by each client on its own.
//
//			The track is the kart_race_manager's "music" (a Kart.Music.* game
//			sound, networked on the game rules). It starts at GO, loops while
//			the race runs, and fades out when the local kart finishes (with
//			the finish sting) or when the race ends for everyone.
//			On the final lap it cross-fades to "music_final", if the map has
//			one, once the final lap jingle has played. A spectator hears the
//			track for the lap of the kart they watch.
//			kart_music_volume scales it; 0 silences it.
//
//			Which track plays follows the networked race state, not events, so
//			a respawn or a full update changes nothing. The sounds are held by
//			their engine guid: a CSoundPatch needs an entity to fade or stop,
//			and the local player's doesn't outlive every full update.
//
//=============================================================================//

#include "cbase.h"
#include "c_hl2mp_player.h"
#include "hl2mp_gamerules.h"
#include "kart_race_shared.h"
#include "igamesystem.h"
#include "engine/IEngineSound.h"
#include "soundchars.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"

extern ISoundEmitterSystemBase *soundemitterbase;

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define KART_MUSIC_CROSSFADE_TIME	1.0f
#define KART_MUSIC_RETRY_TIME		5.0f	// a track that stops sooner than this after starting waits this long to start again
#define KART_MUSIC_MIN_VOLUME		0.01f	// a fade in starts here: the engine may skip a sound started at 0
#define KART_MUSIC_MAX_JINGLE_TIME	3.0f

ConVar kart_music_volume( "kart_music_volume", "0.6", FCVAR_ARCHIVE, "Volume of the kart race music and finish sting, 0 to 1. 0 turns the music off.", true, 0.0f, true, 1.0f );
ConVar kart_music_fade_time( "kart_music_fade_time", "2", FCVAR_ARCHIVE, "Seconds the kart race music takes to fade out at the finish.", true, 0.0f, true, 10.0f );

//-----------------------------------------------------------------------------
// Purpose: One playing game sound with a volume ramp.
//-----------------------------------------------------------------------------
class CKartMusicVoice
{
public:
	CKartMusicVoice()
	{
		m_szSound[0] = '\0';
		m_nGuid = 0;
		m_flScriptVolume = 1.0f;
		m_flLevel = m_flTarget = m_flRate = 0.0f;
		m_flSentVolume = -1.0f;
		m_flStartTime = 0.0f;
	}

	void Play( const char *pszSound, float flLevel );
	void Stop( void );
	void Fade( float flTarget, float flTime );
	void Update( float flDeltaTime, bool bLoop );

	// Between Play and Stop, or the end of a fade out.
	bool IsActive( void ) const { return m_szSound[0] != '\0'; }
	bool IsSound( const char *pszSound ) const { return IsActive() && !Q_stricmp( m_szSound, pszSound ); }

private:
	void Emit( void );
	float GetVolume( void ) const { return clamp( m_flLevel * m_flScriptVolume * kart_music_volume.GetFloat(), 0.0f, 1.0f ); }

	char m_szSound[KART_MUSIC_NAME_LENGTH];
	int m_nGuid;				// 0 when the engine didn't start it
	float m_flScriptVolume;
	float m_flLevel;			// the ramp, 0 to 1
	float m_flTarget;
	float m_flRate;				// level per second
	float m_flSentVolume;		// volume the engine was last given
	float m_flStartTime;		// realtime of the last Emit
};

void CKartMusicVoice::Emit( void )
{
	m_nGuid = 0;
	m_flStartTime = gpGlobals->realtime;

	CSoundParameters params;
	if ( !soundemitterbase->GetParametersForSound( m_szSound, params, GENDER_NONE ) )
		return;

	m_flScriptVolume = params.volume;
	m_flSentVolume = GetVolume();

	// The last guid stays what it was when the engine rejects the sound.
	int nLastGuid = enginesound->GetGuidForLastSoundEmitted();
	CLocalPlayerFilter filter;
	enginesound->EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, params.channel, params.soundname, m_flSentVolume, params.soundlevel, 0, params.pitch );
	int nGuid = enginesound->GetGuidForLastSoundEmitted();
	if ( nGuid != nLastGuid )
	{
		m_nGuid = nGuid;
	}
}

void CKartMusicVoice::Play( const char *pszSound, float flLevel )
{
	Stop();
	C_BaseEntity::PrecacheScriptSound( pszSound );
	Q_strncpy( m_szSound, pszSound, sizeof( m_szSound ) );
	m_flLevel = m_flTarget = flLevel;
	Emit();
}

void CKartMusicVoice::Stop( void )
{
	if ( m_nGuid )
	{
		enginesound->StopSoundByGuid( m_nGuid );
		m_nGuid = 0;
	}
	m_szSound[0] = '\0';
}

// Fading to 0 stops the sound at the end.
void CKartMusicVoice::Fade( float flTarget, float flTime )
{
	if ( !IsActive() || m_flTarget == flTarget )
		return;

	m_flTarget = flTarget;
	if ( flTime > 0.0f )
	{
		m_flRate = 1.0f / flTime;
	}
	else
	{
		m_flLevel = flTarget;
	}
}

void CKartMusicVoice::Update( float flDeltaTime, bool bLoop )
{
	if ( !IsActive() )
		return;

	m_flLevel = Approach( m_flTarget, m_flLevel, m_flRate * flDeltaTime );
	if ( m_flLevel <= 0.0f && m_flTarget <= 0.0f )
	{
		Stop();
		return;
	}

	if ( !m_nGuid || !enginesound->IsSoundStillPlaying( m_nGuid ) )
	{
		m_nGuid = 0;
		if ( !bLoop || m_flTarget <= 0.0f )
		{
			Stop();
		}
		else if ( gpGlobals->realtime >= m_flStartTime + KART_MUSIC_RETRY_TIME )
		{
			// mp3s don't loop by themselves: start the track over once it has played.
			Emit();
		}
		return;
	}

	float flVolume = GetVolume();
	if ( flVolume != m_flSentVolume )
	{
		m_flSentVolume = flVolume;
		enginesound->SetVolumeByGuid( m_nGuid, flVolume );
	}
}

class CKartMusic : public CAutoGameSystemPerFrame
{
public:
	CKartMusic() : CAutoGameSystemPerFrame( "CKartMusic" )
	{
		m_iTrack = 0;
		m_flLastUpdate = 0.0f;
		m_bDoneThisRace = false;
		ResetLap();
	}

	virtual void LevelShutdownPreEntity( void )
	{
		StopTracks();
		m_Sting.Stop();
		m_bDoneThisRace = false;
		ResetLap();
	}

	virtual void Update( float frametime );

private:
	void UpdateRace( void );
	void UpdateLap( CHL2MPRules *pRules, C_HL2MP_Player *pLocal );
	void ResetLap( void );
	void SetTrack( const char *pszSound );
	void FadeOutTracks( float flFadeTime );
	void StopTracks( void );

	CKartMusicVoice m_Tracks[2];	// the track playing and the one it cross-fades from
	int m_iTrack;					// the former
	CKartMusicVoice m_Sting;
	float m_flLastUpdate;			// realtime
	bool m_bDoneThisRace;			// the local kart finished: no music until the next race

	int m_nLapKart;					// entindex of the kart m_bFinalLap is about, 0 for none yet
	bool m_bFinalLap;				// it is on the final lap
	float m_flFinalTrackTime;		// realtime the final lap jingle is over
};

static CKartMusic g_KartMusic;

void CKartMusic::ResetLap( void )
{
	m_nLapKart = 0;
	m_bFinalLap = false;
	m_flFinalTrackTime = 0.0f;
}

void CKartMusic::StopTracks( void )
{
	m_Tracks[0].Stop();
	m_Tracks[1].Stop();
}

void CKartMusic::FadeOutTracks( float flFadeTime )
{
	m_Tracks[0].Fade( 0.0f, flFadeTime );
	m_Tracks[1].Fade( 0.0f, flFadeTime );
}

//-----------------------------------------------------------------------------
// Purpose: Makes pszSound the track that plays, cross-fading from the current
//			one. Called every frame of the race.
//-----------------------------------------------------------------------------
void CKartMusic::SetTrack( const char *pszSound )
{
	if ( !pszSound[0] )
	{
		FadeOutTracks( KART_MUSIC_CROSSFADE_TIME );
		return;
	}

	if ( !m_Tracks[m_iTrack].IsSound( pszSound ) )
	{
		CKartMusicVoice &from = m_Tracks[m_iTrack];
		m_iTrack = !m_iTrack;

		// Back to the track that is still fading out: only turn it up again.
		if ( !m_Tracks[m_iTrack].IsSound( pszSound ) )
		{
			m_Tracks[m_iTrack].Play( pszSound, from.IsActive() ? KART_MUSIC_MIN_VOLUME : 1.0f );
		}
		from.Fade( 0.0f, KART_MUSIC_CROSSFADE_TIME );
	}

	m_Tracks[m_iTrack].Fade( 1.0f, KART_MUSIC_CROSSFADE_TIME );
}

// Seconds the final lap jingle plays.
static float KartMusic_GetJingleTime( void )
{
	CSoundParameters params;
	if ( !soundemitterbase->GetParametersForSound( KART_SOUND_FINAL_LAP, params, GENDER_NONE ) )
		return 0.0f;

	float flDuration = enginesound->GetSoundDuration( PSkipSoundChars( params.soundname ) ) * PITCH_NORM / MAX( params.pitch, 1 );
	return clamp( flDuration, 0.0f, KART_MUSIC_MAX_JINGLE_TIME );
}

//-----------------------------------------------------------------------------
// Purpose: Follows the lap of the local kart, or of the kart being watched.
//			With neither (free look, or no entity yet) the last answer stands.
//-----------------------------------------------------------------------------
void CKartMusic::UpdateLap( CHL2MPRules *pRules, C_HL2MP_Player *pLocal )
{
	C_HL2MP_Player *pKart = pLocal;
	if ( pLocal && pLocal->IsObserver() )
	{
		int nMode = pLocal->GetObserverMode();
		pKart = ( nMode == OBS_MODE_CHASE || nMode == OBS_MODE_IN_EYE ) ? ToHL2MPPlayer( pLocal->GetObserverTarget() ) : NULL;
	}
	if ( !pKart )
		return;

	// A 1-lap race has no final lap jingle, and no other lap to tell it from.
	int nLaps = pRules->GetKartLaps();
	bool bFinalLap = nLaps > 1 && pKart->GetKartLap() >= nLaps;

	if ( bFinalLap && !m_bFinalLap )
	{
		// The jingle only plays for the local kart, as it crosses the line.
		bool bJingle = pKart == pLocal && m_nLapKart == pKart->entindex();
		m_flFinalTrackTime = gpGlobals->realtime + ( bJingle ? KartMusic_GetJingleTime() : 0.0f );
	}

	m_nLapKart = pKart->entindex();
	m_bFinalLap = bFinalLap;
}

void CKartMusic::UpdateRace( void )
{
	CHL2MPRules *pRules = HL2MPRules();
	if ( !pRules )
		return;

	KartRaceState_t state = pRules->GetKartRaceState();
	if ( state != KART_RACE_STATE_RACING && state != KART_RACE_STATE_FINISHING )
	{
		// The race is over for everyone, or hasn't started: the next GO starts the music.
		FadeOutTracks( kart_music_fade_time.GetFloat() );
		m_bDoneThisRace = false;
		ResetLap();
		return;
	}

	C_HL2MP_Player *pPlayer = C_HL2MP_Player::GetLocalHL2MPPlayer();
	if ( pPlayer && pPlayer->IsKartFinished() && !m_bDoneThisRace )
	{
		m_bDoneThisRace = true;
		FadeOutTracks( kart_music_fade_time.GetFloat() );
		if ( kart_music_volume.GetFloat() > 0.0f )
		{
			m_Sting.Play( KART_SOUND_MUSIC_FINISH, 1.0f );
		}
	}

	if ( m_bDoneThisRace )
		return;

	UpdateLap( pRules, pPlayer );

	if ( kart_music_volume.GetFloat() <= 0.0f )
	{
		StopTracks();
		return;
	}

	const char *pszMusic = pRules->GetKartMusic();
	const char *pszFinal = pRules->GetKartMusicFinal();
	bool bFinal = m_bFinalLap && pszFinal[0] && gpGlobals->realtime >= m_flFinalTrackTime;
	SetTrack( bFinal ? pszFinal : pszMusic );
}

void CKartMusic::Update( float frametime )
{
	float flDeltaTime = MAX( gpGlobals->realtime - m_flLastUpdate, 0.0f );
	m_flLastUpdate = gpGlobals->realtime;

	UpdateRace();

	m_Tracks[0].Update( flDeltaTime, true );
	m_Tracks[1].Update( flDeltaTime, true );
	m_Sting.Update( flDeltaTime, false );
}
