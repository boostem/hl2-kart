//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: The Quick Race dialog (resource/ui/KartQuickRace.res): pick a track,
//			laps, bots and their difficulty, and start a local race.
//			kart_quick_race opens and closes it; the main menu
//			(resource/GameMenu.res) runs that.
//
//			The tracks come from scripts/kart_tracks.txt, so a new one needs no
//			code change.
//
//=============================================================================//

#include "cbase.h"
#include "kart_race_shared.h"
#include "filesystem.h"
#include "ienginevgui.h"
#include "KeyValues.h"

#include <vgui/IScheme.h>
#include <vgui/IVGui.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/Frame.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/SectionedListPanel.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

#define KART_TRACKS_FILE			"scripts/kart_tracks.txt"
#define KART_QUICK_RACE_PLAYERS		8
#define KART_QUICK_RACE_MAX_BOTS	( KART_QUICK_RACE_PLAYERS - 1 )
#define KART_QUICK_RACE_LAPS		3	// for a track that doesn't say
#define KART_QUICK_RACE_START_TICKS	3

// The last choices, for the next time the dialog opens.
static ConVar cl_kart_quick_track( "cl_kart_quick_track", "", FCVAR_ARCHIVE, "Map last picked in the Quick Race dialog." );
static ConVar cl_kart_quick_bots( "cl_kart_quick_bots", "3", FCVAR_ARCHIVE, "Bots last picked in the Quick Race dialog.", true, 0, true, KART_QUICK_RACE_MAX_BOTS );
static ConVar cl_kart_quick_difficulty( "cl_kart_quick_difficulty", "1", FCVAR_ARCHIVE, "Bot difficulty last picked in the Quick Race dialog: 0 easy, 1 normal, 2 hard.", true, 0, true, 2 );

static const char *s_pszDifficulties[] = { "EASY", "NORMAL", "HARD" };

struct KartTrack_t
{
	char	szMap[64];
	char	szName[64];
	char	szThumbnail[MAX_PATH];	// relative to materials/vgui/, "" for none
	int		nLaps;
};

//-----------------------------------------------------------------------------
// The window. Made when it opens, deleted when it closes.
//-----------------------------------------------------------------------------
class CKartQuickRace : public Frame
{
	DECLARE_CLASS_SIMPLE( CKartQuickRace, Frame );

public:
	CKartQuickRace();

	virtual void ApplySchemeSettings( IScheme *pScheme );
	virtual void OnCommand( const char *pszCommand );
	virtual void OnKeyCodeTyped( KeyCode code );
	virtual void OnTick( void );

private:
	MESSAGE_FUNC_INT( OnItemSelected, "ItemSelected", itemID );

	void	LoadTracks( void );
	void	FillTrackList( IScheme *pScheme );
	void	SelectTrack( int iTrack );
	void	UpdateValues( void );
	void	StartRace( void );

	CUtlVector< KartTrack_t > m_Tracks;
	int		m_iTrack;		// -1: there are none
	int		m_nLaps;
	int		m_nBots;
	int		m_nDifficulty;
	int		m_nStartTicks;	// ticks left without a server before the map loads; 0: not starting

	SectionedListPanel	*m_pTrackList;
	ImagePanel			*m_pThumbnail;
	Label				*m_pNoThumbnail;
	Label				*m_pLaps;
	Label				*m_pBots;
	Label				*m_pDifficulty;
	Button				*m_pStart;
};

static DHANDLE< CKartQuickRace > s_hKartQuickRace;

CKartQuickRace::CKartQuickRace() : BaseClass( NULL, "KartQuickRace" )
{
	SetParent( enginevgui->GetPanel( PANEL_GAMEUIDLL ) );
	SetScheme( scheme()->LoadSchemeFromFileEx( enginevgui->GetPanel( PANEL_CLIENTDLL ), "resource/ClientScheme.res", "ClientScheme" ) );
	SetProportional( true );
	SetTitleBarVisible( false );
	SetCloseButtonVisible( false );
	SetMoveable( false );
	SetSizeable( false );
	SetDeleteSelfOnClose( true );
	SetKeyBoardInputEnabled( true );
	SetMouseInputEnabled( true );

	m_pTrackList = new SectionedListPanel( this, "TrackList" );
	m_pTrackList->AddActionSignalTarget( this );
	m_pTrackList->SetKeyBoardInputEnabled( false );	// OnKeyCodeTyped has the keys
	m_pNoThumbnail = new Label( this, "NoThumbnail", "" );
	m_pThumbnail = new ImagePanel( this, "Thumbnail" );
	m_pLaps = new Label( this, "Laps", "" );
	m_pBots = new Label( this, "Bots", "" );
	m_pDifficulty = new Label( this, "Difficulty", "" );
	m_pStart = new Button( this, "Start", "", this, "start" );

	m_iTrack = -1;
	m_nStartTicks = 0;
	m_nLaps = KART_QUICK_RACE_LAPS;
	m_nBots = cl_kart_quick_bots.GetInt();
	m_nDifficulty = cl_kart_quick_difficulty.GetInt();

	LoadTracks();
	FOR_EACH_VEC( m_Tracks, i )
	{
		if ( i == 0 || !V_stricmp( m_Tracks[i].szMap, cl_kart_quick_track.GetString() ) )
		{
			m_iTrack = i;
			m_nLaps = m_Tracks[i].nLaps;
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Reads the track list, leaving out tracks whose map isn't there.
//-----------------------------------------------------------------------------
void CKartQuickRace::LoadTracks( void )
{
	KeyValues::AutoDelete pFile( "KartTracks" );
	if ( !pFile->LoadFromFile( g_pFullFileSystem, KART_TRACKS_FILE, "GAME" ) )
	{
		Warning( "[kart] Can't read %s.\n", KART_TRACKS_FILE );
		return;
	}

	FOR_EACH_TRUE_SUBKEY( pFile, pTrack )
	{
		const char *pszMap = pTrack->GetString( "map" );
		if ( !pszMap[0] || !g_pFullFileSystem->FileExists( VarArgs( "maps/%s.bsp", pszMap ), "GAME" ) )
		{
			Warning( "[kart] %s: no map \"%s\", track left out.\n", KART_TRACKS_FILE, pszMap );
			continue;
		}

		KartTrack_t &track = m_Tracks[ m_Tracks.AddToTail() ];
		V_strcpy_safe( track.szMap, pszMap );
		V_strcpy_safe( track.szName, pTrack->GetString( "name", pszMap ) );
		V_strcpy_safe( track.szThumbnail, pTrack->GetString( "thumbnail" ) );
		track.nLaps = clamp( pTrack->GetInt( "laps", KART_QUICK_RACE_LAPS ), 1, KART_MAX_LAPS );
	}
}

void CKartQuickRace::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/ui/KartQuickRace.res" );

	const Color amber = pScheme->GetColor( "KartAmber", Color( 255, 176, 0, 255 ) );
	const Color white = pScheme->GetColor( "KartWhite", Color( 255, 255, 255, 255 ) );
	const Color clear( 0, 0, 0, 0 );
	const Color faint( 255, 255, 255, 25 );
	const HFont hFont = pScheme->GetFont( "KartHudSmall", IsProportional() );

	// The HUD's panel color, but dark enough to read on, like the message of the day.
	const Color bg = pScheme->GetColor( "KartPanelBg", Color( 0, 0, 0, 110 ) );
	SetBgColor( Color( bg.r(), bg.g(), bg.b(), 220 ) );
	SetPaintBackgroundType( 2 );
	SetBorder( NULL );

	// Labels named "...Label" and the title are amber, values white. Buttons are labels too.
	for ( int i = 0; i < GetChildCount(); i++ )
	{
		Label *pLabel = dynamic_cast< Label * >( GetChild( i ) );
		if ( !pLabel )
			continue;

		// Now, or the label's own scheme settings would undo these later.
		pLabel->InvalidateLayout( true, true );

		const bool bTitle = !V_strcmp( pLabel->GetName(), "Title" );
		pLabel->SetFont( bTitle ? pScheme->GetFont( "KartMenuTitle", IsProportional() ) : hFont );

		Button *pButton = dynamic_cast< Button * >( pLabel );
		if ( pButton )
		{
			pButton->SetDefaultColor( white, faint );
			pButton->SetArmedColor( amber, faint );
			pButton->SetDepressedColor( amber, faint );
			pButton->SetButtonBorderEnabled( false );
			pButton->SetKeyBoardInputEnabled( false );	// or Enter would press the last one clicked
		}
		else
		{
			pLabel->SetFgColor( bTitle || V_strstr( pLabel->GetName(), "Label" ) ? amber : white );
		}

		// Setting the text again measures it in the new font; it is cut short otherwise.
		char szText[128];
		pLabel->GetText( szText, sizeof( szText ) );
		pLabel->SetText( szText );
	}
	m_pNoThumbnail->SetBgColor( faint );
	m_pNoThumbnail->SetPaintBackgroundEnabled( true );

	m_pTrackList->InvalidateLayout( true, true );
	m_pTrackList->SetBgColor( clear );
	m_pTrackList->SetBorder( NULL );
	FillTrackList( pScheme );

	m_pStart->SetEnabled( m_iTrack >= 0 );
	SelectTrack( m_iTrack );
}

//-----------------------------------------------------------------------------
// Purpose: One row per track; a row's item id is its index in m_Tracks. The
//			column scales with the screen, so it is made with the scheme.
//-----------------------------------------------------------------------------
void CKartQuickRace::FillTrackList( IScheme *pScheme )
{
	const HFont hFont = pScheme->GetFont( "KartHudSmall", IsProportional() );

	m_pTrackList->DeleteAllItems();
	m_pTrackList->RemoveAllSections();
	m_pTrackList->SetDrawHeaders( false );
	m_pTrackList->SetHeaderFont( hFont );	// not drawn, but ScrollToItem takes it for the row height
	m_pTrackList->AddSection( 0, "" );
	m_pTrackList->SetFontSection( 0, hFont );
	m_pTrackList->SetSectionAlwaysVisible( 0 );
	m_pTrackList->AddColumnToSection( 0, "name", "", 0, m_pTrackList->GetWide(), hFont );

	FOR_EACH_VEC( m_Tracks, i )
	{
		KeyValues::AutoDelete pRow( "track" );
		pRow->SetString( "name", m_Tracks[i].szName );
		const int iItem = m_pTrackList->AddItem( 0, pRow );
		Assert( iItem == i );
		m_pTrackList->SetItemFont( iItem, hFont );
	}
}

void CKartQuickRace::OnItemSelected( int itemID )
{
	// -1 when SelectTrack clears the selection.
	if ( m_Tracks.IsValidIndex( itemID ) )
	{
		SelectTrack( itemID );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Marks the track in the list and shows its picture or the placeholder.
//			Another track than before also brings its own number of laps.
//-----------------------------------------------------------------------------
void CKartQuickRace::SelectTrack( int iTrack )
{
	if ( iTrack != m_iTrack )
	{
		m_iTrack = iTrack;
		m_nLaps = m_Tracks[iTrack].nLaps;
	}

	IScheme *pScheme = scheme()->GetIScheme( GetScheme() );
	const Color amber = pScheme->GetColor( "KartAmber", Color( 255, 176, 0, 255 ) );
	const Color white = pScheme->GetColor( "KartWhite", Color( 255, 255, 255, 255 ) );
	FOR_EACH_VEC( m_Tracks, i )
	{
		m_pTrackList->SetItemFgColor( i, i == iTrack ? amber : white );
		m_pTrackList->SetItemBgColor( i, Color( 255, 255, 255, i == iTrack ? 25 : 0 ) );
	}
	if ( iTrack >= 0 )
	{
		// The list's own selection is black on red in this scheme.
		m_pTrackList->ClearSelection();
		m_pTrackList->InvalidateLayout( true );		// ScrollToItem needs the rows in place
		m_pTrackList->ScrollToItem( iTrack );
	}

	const char *pszThumbnail = iTrack >= 0 ? m_Tracks[iTrack].szThumbnail : "";
	const bool bThumbnail = pszThumbnail[0] &&
		g_pFullFileSystem->FileExists( VarArgs( "materials/vgui/%s.vmt", pszThumbnail ), "GAME" );
	if ( bThumbnail )
	{
		m_pThumbnail->SetImage( pszThumbnail );
	}
	m_pThumbnail->SetVisible( bThumbnail );
	m_pNoThumbnail->SetVisible( !bThumbnail );
	m_pNoThumbnail->SetText( iTrack >= 0 ? "NO PICTURE" : "NO TRACKS FOUND" );

	UpdateValues();
}

void CKartQuickRace::UpdateValues( void )
{
	m_pLaps->SetText( VarArgs( "%d", m_nLaps ) );
	m_pBots->SetText( m_nBots ? VarArgs( "%d", m_nBots ) : "NONE" );
	m_pDifficulty->SetText( s_pszDifficulties[m_nDifficulty] );
}

void CKartQuickRace::OnCommand( const char *pszCommand )
{
	int nStep;
	if ( sscanf( pszCommand, "laps %d", &nStep ) == 1 )
	{
		m_nLaps = clamp( m_nLaps + nStep, 1, KART_MAX_LAPS );
		UpdateValues();
	}
	else if ( sscanf( pszCommand, "bots %d", &nStep ) == 1 )
	{
		m_nBots = clamp( m_nBots + nStep, 0, KART_QUICK_RACE_MAX_BOTS );
		UpdateValues();
	}
	else if ( sscanf( pszCommand, "difficulty %d", &nStep ) == 1 )
	{
		m_nDifficulty = clamp( m_nDifficulty + nStep, 0, ARRAYSIZE( s_pszDifficulties ) - 1 );
		UpdateValues();
	}
	else if ( !V_strcmp( pszCommand, "start" ) )
	{
		StartRace();
	}
	else if ( !V_strcmp( pszCommand, "cancel" ) )
	{
		Close();
	}
	else
	{
		BaseClass::OnCommand( pszCommand );
	}
}

void CKartQuickRace::OnKeyCodeTyped( KeyCode code )
{
	if ( code == KEY_ENTER )
		StartRace();
	else if ( code == KEY_ESCAPE )
		Close();
	else if ( code == KEY_UP && m_iTrack > 0 )
		SelectTrack( m_iTrack - 1 );
	else if ( code == KEY_DOWN && m_iTrack >= 0 && m_iTrack < m_Tracks.Count() - 1 )
		SelectTrack( m_iTrack + 1 );
	else
		BaseClass::OnKeyCodeTyped( code );
}

//-----------------------------------------------------------------------------
// Purpose: Leaves the current game, which can be the menu's background map. The
//			rest waits for that in OnTick: maxplayers is refused while a server
//			runs, and the bots would join the old map.
//-----------------------------------------------------------------------------
void CKartQuickRace::StartRace( void )
{
	if ( m_iTrack < 0 || m_nStartTicks > 0 )
		return;

	cl_kart_quick_track.SetValue( m_Tracks[m_iTrack].szMap );
	cl_kart_quick_bots.SetValue( m_nBots );
	cl_kart_quick_difficulty.SetValue( m_nDifficulty );

	engine->ClientCmd_Unrestricted( "disconnect\n" );
	m_nStartTicks = KART_QUICK_RACE_START_TICKS;
	ivgui()->AddTickSignal( GetVPanel(), 50 );
	SetVisible( false );
}

//-----------------------------------------------------------------------------
// Purpose: Sets the convars and loads the map once the old server is gone. They
//			are the server's, but it runs in this process, so they can be set
//			before the map loads.
//-----------------------------------------------------------------------------
void CKartQuickRace::OnTick( void )
{
	BaseClass::OnTick();

	if ( m_nStartTicks <= 0 )
		return;

	if ( engine->IsConnected() )
	{
		m_nStartTicks = KART_QUICK_RACE_START_TICKS;
		return;
	}
	if ( --m_nStartTicks > 0 )
		return;

	// Bots join one a second: wait for all of them, or the race starts with the first few.
	char szCommand[512];
	V_sprintf_safe( szCommand,
		"kart_laps %d; kart_bot_quota %d; kart_bot_difficulty %d; kart_min_players %d; maxplayers %d; map %s\n",
		m_nLaps, m_nBots, m_nDifficulty, m_nBots + 1, KART_QUICK_RACE_PLAYERS, m_Tracks[m_iTrack].szMap );
	engine->ClientCmd_Unrestricted( szCommand );

	MarkForDeletion();
}

CON_COMMAND( kart_quick_race, "Open or close the Quick Race dialog: pick a track, laps and bots." )
{
	if ( s_hKartQuickRace.Get() )
	{
		s_hKartQuickRace->Close();
		return;
	}

	s_hKartQuickRace = new CKartQuickRace;
	s_hKartQuickRace->Activate();
}
