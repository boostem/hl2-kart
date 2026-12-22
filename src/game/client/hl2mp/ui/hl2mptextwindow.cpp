//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "hl2mptextwindow.h"
#include "backgroundpanel.h"
#include "kart_shareddefs.h"
#include "networkstringtabledefs.h"
#include <cdll_client_int.h>

#include <vgui/IScheme.h>
#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include <filesystem.h>
#include <KeyValues.h>
#include <convar.h>
#include <vgui_controls/ImageList.h>

#include <vgui_controls/TextEntry.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/BuildGroup.h>

#include "IGameUIFuncs.h" // for key bindings
#include <igameresources.h>
extern IGameUIFuncs *gameuifuncs; // for key binding details

#include <game/client/iviewport.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

extern INetworkStringTable *g_pStringTableInfoPanel;

// The last message of the day closed with OK, for as long as the game runs. By
// content, so another server's message, or an edited one, still shows.
static bool s_bMotdRead = false;
static CRC32_t s_MotdReadCRC = 0;

// What CreateBackground() makes: HL2DM's window frame and logo.
static const char *s_pszHL2MPBackground[] =
{
	"TopLeftPanel", "TopRightPanel", "BottomLeftPanel", "BottomRightPanel",
	"TopSolid", "UpperMiddleSolid", "LowerMiddleSolid", "BottomSolid",
	"TopClear", "BottomClear", "LeftClear", "RightClear",
	"ExclamationPanel", "CaptionLabel",
};

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CHL2MPTextWindow::CHL2MPTextWindow(IViewPort *pViewPort) : CTextWindow( pViewPort )
{
	SetProportional( true );

	m_iScoreBoardKey = BUTTON_CODE_INVALID; // this is looked up in Activate()

	CreateBackground( this );
	m_backgroundLayoutFinished = false;
	m_bKartStyle = false;
}

//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CHL2MPTextWindow::~CHL2MPTextWindow()
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHL2MPTextWindow::Update()
{
	BaseClass::Update();

	m_pOK->RequestFocus();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHL2MPTextWindow::SetVisible(bool state)
{
	BaseClass::SetVisible(state);

	if ( state )
	{
		m_pOK->RequestFocus();
	}
}

//-----------------------------------------------------------------------------
// Purpose: shows the text window
//-----------------------------------------------------------------------------
void CHL2MPTextWindow::ShowPanel(bool bShow)
{
	if ( bShow )
	{
		CRC32_t crc;
		if ( kart_enabled.GetBool() && s_bMotdRead && GetMotdChecksum( crc ) && crc == s_MotdReadCRC )
		{
			// Read already: the server sends it on every map. The viewport has
			// just made this its active panel, so take that back.
			gViewPortInterface->ShowPanel( this, false );
			return;
		}

		UseKartStyle( kart_enabled.GetBool() );

		// get key binding if shown
		if ( m_iScoreBoardKey == BUTTON_CODE_INVALID ) // you need to lookup the jump key AFTER the engine has loaded
		{
			m_iScoreBoardKey = gameuifuncs->GetButtonCodeForBind( "showscores" );
		}
	}

	BaseClass::ShowPanel( bShow );
}

//-----------------------------------------------------------------------------
// Purpose: OK: the message of the day was read.
//-----------------------------------------------------------------------------
void CHL2MPTextWindow::OnCommand( const char *command )
{
	CRC32_t crc;
	if ( !Q_strcmp( command, "okay" ) && GetMotdChecksum( crc ) )
	{
		s_bMotdRead = true;
		s_MotdReadCRC = crc;
	}

	BaseClass::OnCommand( command );
}

//-----------------------------------------------------------------------------
// Purpose: Checksum of the server's message of the day. False when the window
//			holds something else, or there is no message.
//-----------------------------------------------------------------------------
bool CHL2MPTextWindow::GetMotdChecksum( CRC32_t &crc ) const
{
	if ( m_nContentType != TYPE_INDEX || Q_strcmp( m_szMessage, "motd" ) || !g_pStringTableInfoPanel )
		return false;

	int index = g_pStringTableInfoPanel->FindStringIndex( m_szMessage );
	if ( index == ::INVALID_STRING_INDEX )
		return false;

	int length = 0;
	const void *pData = g_pStringTableInfoPanel->GetStringUserData( index, &length );
	if ( !pData || length <= 0 )
		return false;

	crc = CRC32_ProcessSingleBuffer( pData, length );
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Switches between the kart and the HL2DM look.
//-----------------------------------------------------------------------------
void CHL2MPTextWindow::UseKartStyle( bool bKart )
{
	if ( m_bKartStyle != bKart )
	{
		m_bKartStyle = bKart;
		m_backgroundLayoutFinished = false;
		InvalidateLayout( true, true );
	}

	if ( m_bKartStyle )
	{
		// Again: the children may have loaded their own colors after us.
		ApplyKartColors();
	}
}

void CHL2MPTextWindow::ApplyKartColors( void )
{
	IScheme *pScheme = scheme()->GetIScheme( GetScheme() );
	if ( !pScheme )
		return;

	// The HUD's panel color, but dark enough to read a page of text on.
	Color bg = pScheme->GetColor( "KartPanelBg", Color( 0, 0, 0, 110 ) );
	SetBgColor( Color( bg.r(), bg.g(), bg.b(), 220 ) );
	SetPaintBackgroundType( 2 );
	SetBorder( NULL );

	Color clear( 0, 0, 0, 0 );
	HFont hTextFont = pScheme->GetFont( "KartHudSmall", IsProportional() );

	m_pTitleLabel->SetFont( pScheme->GetFont( "KartHudMedium", IsProportional() ) );
	m_pTitleLabel->SetFgColor( pScheme->GetColor( "KartAmber", Color( 255, 176, 0, 255 ) ) );

	m_pTextMessage->SetFont( hTextFont );
	m_pTextMessage->SetFgColor( pScheme->GetColor( "KartWhite", Color( 255, 255, 255, 255 ) ) );
	m_pTextMessage->SetBgColor( clear );
	m_pTextMessage->SetBorder( NULL );

	m_pOK->SetFont( hTextFont );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHL2MPTextWindow::OnKeyCodePressed(KeyCode code)
{
	if ( m_iScoreBoardKey != BUTTON_CODE_INVALID && m_iScoreBoardKey == code )
	{
		gViewPortInterface->ShowPanel( PANEL_SCOREBOARD, true );
		gViewPortInterface->PostMessageToPanel( PANEL_SCOREBOARD, new KeyValues( "PollHideCode", "code", code ) );
	}
	else
	{
		BaseClass::OnKeyCodePressed( code );
	}
}

//-----------------------------------------------------------------------------
// Purpose: The CS background is painted by image panels, so we should do nothing
//-----------------------------------------------------------------------------
void CHL2MPTextWindow::PaintBackground()
{
	if ( m_bKartStyle )
	{
		BaseClass::PaintBackground();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Scale / center the window
//-----------------------------------------------------------------------------
void CHL2MPTextWindow::PerformLayout()
{
	BaseClass::PerformLayout();

	// KartMotd.res places everything itself
	if ( m_bKartStyle )
		return;

	// stretch the window to fullscreen
	if ( !m_backgroundLayoutFinished )
		LayoutBackgroundPanel( this );
	m_backgroundLayoutFinished = true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHL2MPTextWindow::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	// TextWindow.res finds the window as "info" but renames it "TextWindow", so
	// it would miss it (and its size) when loaded again.
	SetName( PANEL_INFO );

	BaseClass::ApplySchemeSettings( pScheme );

	for ( int i = 0; i < ARRAYSIZE( s_pszHL2MPBackground ); i++ )
	{
		Panel *pPanel = FindChildByName( s_pszHL2MPBackground[i] );
		if ( pPanel )
		{
			pPanel->SetVisible( !m_bKartStyle );
		}
	}

	if ( m_bKartStyle )
	{
		LoadControlSettings( "resource/ui/KartMotd.res" );
		ApplyKartColors();
		Update();	// the .res has put its placeholder title back
		return;
	}

	ApplyBackgroundSchemeSettings( this, pScheme );
}

CHL2MPSpectatorGUI::CHL2MPSpectatorGUI(IViewPort *pViewPort) : CSpectatorGUI(pViewPort)
{
}


bool CHL2MPSpectatorGUI::NeedsUpdate( void )
{
	if ( !C_BasePlayer::GetLocalPlayer() )
		return false;

	if ( m_nLastSpecMode != C_BasePlayer::GetLocalPlayer()->GetObserverMode() )
		return true;

	if ( m_nLastSpecTarget != C_BasePlayer::GetLocalPlayer()->GetObserverTarget() )
		return true;

	return BaseClass::NeedsUpdate();
}


void CHL2MPSpectatorGUI::Update()
{
	BaseClass::Update();

	C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

	if( pLocalPlayer )
	{
		m_nLastSpecMode = pLocalPlayer->GetObserverMode();
		m_nLastSpecTarget = pLocalPlayer->GetObserverTarget();
	}
}


