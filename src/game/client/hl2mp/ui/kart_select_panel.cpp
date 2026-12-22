//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: The kart, color and driver selection (resource/ui/KartSelect.res).
//			kart_select opens and closes it: from the main menu
//			(resource/GameMenu.res) and with a key in the game.
//
//			A click sets the userinfo convar at once (cl_kart_model,
//			cl_kart_color, cl_playermodel) and the server does the rest: color
//			and driver change right away, the kart at the next spawn.
//
//=============================================================================//

#include "cbase.h"
#include "kart_shareddefs.h"
#include "c_hl2mp_player.h"
#include "ienginevgui.h"
#include "IGameUIFuncs.h"

#include <vgui/IScheme.h>
#include <vgui/ISurface.h>
#include <vgui/IVGui.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/EditablePanel.h>
#include <vgui_controls/Frame.h>
#include <vgui_controls/Label.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

extern IGameUIFuncs *gameuifuncs;

#define KART_DRIVER_COUNT	( HL2MP_CITIZEN_MODEL_COUNT + HL2MP_COMBINE_MODEL_COUNT )

static const char *KartDriver_GetModel( int iDriver )
{
	if ( iDriver < HL2MP_CITIZEN_MODEL_COUNT )
		return g_ppszRandomCitizenModels[iDriver];
	return g_ppszRandomCombineModels[iDriver - HL2MP_CITIZEN_MODEL_COUNT];
}

static void KartDriver_GetName( int iDriver, char *pszName, int nSize )
{
	// In g_ppszRandomCombineModels order.
	static const char *s_pszCombineNames[HL2MP_COMBINE_MODEL_COUNT] =
	{
		"COMBINE SOLDIER", "PRISON GUARD", "COMBINE ELITE", "METROCOP",
	};

	if ( iDriver < HL2MP_CITIZEN_MODEL_COUNT )
		Q_snprintf( pszName, nSize, "REBEL %d", iDriver + 1 );
	else
		Q_strncpy( pszName, s_pszCombineNames[iDriver - HL2MP_CITIZEN_MODEL_COUNT], nSize );
}

//-----------------------------------------------------------------------------
// One choice: a kart's name, or a swatch filled with a color. The chosen one has
// an amber frame, the one under the mouse a white one.
//-----------------------------------------------------------------------------
class CKartSelectButton : public Button
{
	DECLARE_CLASS_SIMPLE( CKartSelectButton, Button );

public:
	CKartSelectButton( Panel *pParent, const char *pszName, const char *pszText, Panel *pTarget, const char *pszCommand )
		: BaseClass( pParent, pszName, pszText, pTarget, pszCommand )
	{
		m_bChosen = false;
		m_bSwatch = false;
		SetContentAlignment( Label::a_center );
	}

	void SetSwatch( Color color )
	{
		m_bSwatch = true;
		m_SwatchColor = color;
	}

	void SetChosen( bool bChosen ) { m_bChosen = bChosen; }

	virtual void ApplySchemeSettings( IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );

		m_FrameColor = pScheme->GetColor( "KartAmber", Color( 255, 176, 0, 255 ) );
		m_HoverColor = pScheme->GetColor( "KartWhite", Color( 255, 255, 255, 255 ) );

		SetFont( pScheme->GetFont( "KartHudSmall", IsProportional() ) );
		Color clear( 0, 0, 0, 0 );
		SetDefaultColor( m_HoverColor, clear );
		SetArmedColor( m_HoverColor, clear );
		SetDepressedColor( m_FrameColor, clear );
		SetButtonBorderEnabled( false );
	}

	virtual void PaintBackground( void )
	{
		int wide, tall;
		GetSize( wide, tall );

		surface()->DrawSetColor( m_bSwatch ? m_SwatchColor : Color( 255, 255, 255, 25 ) );
		surface()->DrawFilledRect( 0, 0, wide, tall );

		if ( !m_bChosen && !IsArmed() )
			return;

		// The ink line inside keeps the frame apart from a swatch of a like color.
		const int nLine = MAX( scheme()->GetProportionalScaledValueEx( GetScheme(), 2 ), 1 );
		PaintFrame( 0, nLine, m_bChosen ? m_FrameColor : m_HoverColor );
		if ( m_bSwatch )
		{
			PaintFrame( nLine, nLine, Color( 16, 20, 28, 255 ) );
		}
	}

private:
	void PaintFrame( int nInset, int nLine, Color color )
	{
		surface()->DrawSetColor( color );
		for ( int i = nInset; i < nInset + nLine; i++ )
		{
			surface()->DrawOutlinedRect( i, i, GetWide() - i, GetTall() - i );
		}
	}

	bool	m_bChosen;
	bool	m_bSwatch;
	Color	m_SwatchColor;
	Color	m_FrameColor;
	Color	m_HoverColor;
};

//-----------------------------------------------------------------------------
// The window. Made when it opens, deleted when it closes.
//-----------------------------------------------------------------------------
class CKartSelectPanel : public Frame
{
	DECLARE_CLASS_SIMPLE( CKartSelectPanel, Frame );

public:
	CKartSelectPanel( bool bInMenu );

	// Opened from the menu, so part of it and hidden with it.
	bool IsInMenu( void ) const { return m_bInMenu; }

	virtual void ApplySchemeSettings( IScheme *pScheme );
	virtual void PerformLayout( void );
	virtual void OnThink( void );
	virtual void OnTick( void );
	virtual void OnCommand( const char *pszCommand );
	virtual void OnKeyCodePressed( KeyCode code );

private:
	int GetDriver( void ) const;
	void ChangeDriver( int nStep );
	void UpdateChoices( void );
	void LayoutRow( Panel *pRow, CKartSelectButton **ppButtons, int nCount );

	bool	m_bInMenu;
	ButtonCode_t m_iToggleKey;

	EditablePanel		*m_pKartList;
	EditablePanel		*m_pColorList;
	CKartSelectButton	*m_pKarts[KART_BODY_COUNT];
	CKartSelectButton	*m_pColors[KART_COLOR_COUNT];
	CKartSelectButton	*m_pDriverPrev;
	CKartSelectButton	*m_pDriverNext;
	CKartSelectButton	*m_pDone;
	Label				*m_pDriverName;
};

static DHANDLE< CKartSelectPanel > s_hKartSelect;

CKartSelectPanel::CKartSelectPanel( bool bInMenu ) : BaseClass( NULL, "KartSelect" )
{
	m_bInMenu = bInMenu;
	m_iToggleKey = gameuifuncs->GetButtonCodeForBind( "kart_select" );

	SetParent( enginevgui->GetPanel( bInMenu ? PANEL_GAMEUIDLL : PANEL_CLIENTDLL ) );
	SetScheme( scheme()->LoadSchemeFromFileEx( enginevgui->GetPanel( PANEL_CLIENTDLL ), "resource/ClientScheme.res", "ClientScheme" ) );
	SetProportional( true );
	SetTitleBarVisible( false );
	SetCloseButtonVisible( false );
	SetMoveable( false );
	SetSizeable( false );
	SetDeleteSelfOnClose( true );
	SetKeyBoardInputEnabled( true );
	SetMouseInputEnabled( true );

	ivgui()->AddTickSignal( GetVPanel(), 100 );

	m_pKartList = new EditablePanel( this, "KartList" );
	for ( int i = 0; i < KART_BODY_COUNT; i++ )
	{
		m_pKarts[i] = new CKartSelectButton( m_pKartList, "Kart", g_KartBodies[i].pszDisplayName, this, VarArgs( "kart %d", i ) );
	}

	m_pColorList = new EditablePanel( this, "ColorList" );
	for ( int i = 0; i < KART_COLOR_COUNT; i++ )
	{
		const color32 &c = g_KartColors[i];
		m_pColors[i] = new CKartSelectButton( m_pColorList, "Color", "", this, VarArgs( "color %d", i ) );
		m_pColors[i]->SetSwatch( Color( c.r, c.g, c.b, 255 ) );
	}

	m_pDriverPrev = new CKartSelectButton( this, "DriverPrev", "<", this, "driver_prev" );
	m_pDriverName = new Label( this, "DriverName", "" );
	m_pDriverNext = new CKartSelectButton( this, "DriverNext", ">", this, "driver_next" );
	m_pDone = new CKartSelectButton( this, "Done", "DONE", this, "done" );
}

void CKartSelectPanel::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/ui/KartSelect.res" );

	// The HUD's panel color, but dark enough to read on, like the message of the day.
	Color bg = pScheme->GetColor( "KartPanelBg", Color( 0, 0, 0, 110 ) );
	SetBgColor( Color( bg.r(), bg.g(), bg.b(), 220 ) );
	SetPaintBackgroundType( 2 );
	SetBorder( NULL );
	m_pKartList->SetPaintBackgroundEnabled( false );
	m_pColorList->SetPaintBackgroundEnabled( false );

	const Color amber = pScheme->GetColor( "KartAmber", Color( 255, 176, 0, 255 ) );
	const Color white = pScheme->GetColor( "KartWhite", Color( 255, 255, 255, 255 ) );
	const struct
	{
		const char	*pszName;
		const char	*pszFont;
		Color		color;
	} labels[] =
	{
		{ "Title",			"KartMenuTitle",	amber },
		{ "KartLabel",		"KartHudSmall",		amber },
		{ "ColorLabel",		"KartHudSmall",		amber },
		{ "DriverLabel",	"KartHudSmall",		amber },
		{ "DriverName",		"KartHudSmall",		white },
		{ "Hint",			"KartHudSmall",		white },
	};
	for ( int i = 0; i < ARRAYSIZE( labels ); i++ )
	{
		Label *pLabel = dynamic_cast< Label * >( FindChildByName( labels[i].pszName ) );
		if ( pLabel )
		{
			// Now, or the label's own scheme settings would undo these later.
			pLabel->InvalidateLayout( true, true );
			pLabel->SetFont( pScheme->GetFont( labels[i].pszFont, IsProportional() ) );
			pLabel->SetFgColor( labels[i].color );

			// Setting the text again measures it in the new font; it is cut short otherwise.
			char szText[128];
			pLabel->GetText( szText, sizeof( szText ) );
			pLabel->SetText( szText );
		}
	}

	UpdateChoices();
}

void CKartSelectPanel::PerformLayout( void )
{
	BaseClass::PerformLayout();

	LayoutRow( m_pKartList, m_pKarts, KART_BODY_COUNT );
	LayoutRow( m_pColorList, m_pColors, KART_COLOR_COUNT );
}

//-----------------------------------------------------------------------------
// Purpose: Spreads the buttons evenly over the row.
//-----------------------------------------------------------------------------
void CKartSelectPanel::LayoutRow( Panel *pRow, CKartSelectButton **ppButtons, int nCount )
{
	const int nGap = scheme()->GetProportionalScaledValueEx( GetScheme(), 6 );
	const int nTotal = pRow->GetWide() + nGap;
	for ( int i = 0; i < nCount; i++ )
	{
		const int x = nTotal * i / nCount;
		ppButtons[i]->SetBounds( x, 0, nTotal * ( i + 1 ) / nCount - nGap - x, pRow->GetTall() );
	}
}

void CKartSelectPanel::OnThink( void )
{
	BaseClass::OnThink();

	// The convars can change from the console too.
	UpdateChoices();
}

//-----------------------------------------------------------------------------
// Purpose: Shows what the convars say, with the same fallbacks as the server's.
//-----------------------------------------------------------------------------
void CKartSelectPanel::UpdateChoices( void )
{
	static ConVarRef cl_kart_model( "cl_kart_model" );
	static ConVarRef cl_kart_color( "cl_kart_color" );

	int iKart = KartBody_FindByName( cl_kart_model.GetString() );
	if ( iKart < 0 )
		iKart = KartBody_FindByModel( kart_model.GetString() );
	for ( int i = 0; i < KART_BODY_COUNT; i++ )
	{
		m_pKarts[i]->SetChosen( i == iKart );
	}

	int iColor = cl_kart_color.GetInt();
	if ( iColor < 0 || iColor >= KART_COLOR_COUNT )
		iColor = 0;
	for ( int i = 0; i < KART_COLOR_COUNT; i++ )
	{
		m_pColors[i]->SetChosen( i == iColor );
	}

	char szDriver[32];
	KartDriver_GetName( GetDriver(), szDriver, sizeof( szDriver ) );
	m_pDriverName->SetText( szDriver );
}

//-----------------------------------------------------------------------------
// Purpose: Escape opens the pause menu instead of reaching this panel, so that
//			closes it. A tick, because nothing in the game thinks under that menu.
//-----------------------------------------------------------------------------
void CKartSelectPanel::OnTick( void )
{
	BaseClass::OnTick();

	if ( !m_bInMenu && ( !engine->IsInGame() || enginevgui->IsGameUIVisible() ) )
	{
		Close();
	}
}

int CKartSelectPanel::GetDriver( void ) const
{
	static ConVarRef cl_playermodel( "cl_playermodel" );
	for ( int i = 0; i < KART_DRIVER_COUNT; i++ )
	{
		if ( !Q_stricmp( cl_playermodel.GetString(), KartDriver_GetModel( i ) ) )
			return i;
	}
	return 0;
}

void CKartSelectPanel::ChangeDriver( int nStep )
{
	static ConVarRef cl_playermodel( "cl_playermodel" );
	cl_playermodel.SetValue( KartDriver_GetModel( ( GetDriver() + nStep + KART_DRIVER_COUNT ) % KART_DRIVER_COUNT ) );
}

void CKartSelectPanel::OnCommand( const char *pszCommand )
{
	static ConVarRef cl_kart_model( "cl_kart_model" );
	static ConVarRef cl_kart_color( "cl_kart_color" );

	int i;
	if ( sscanf( pszCommand, "kart %d", &i ) == 1 && i >= 0 && i < KART_BODY_COUNT )
		cl_kart_model.SetValue( g_KartBodies[i].pszName );
	else if ( sscanf( pszCommand, "color %d", &i ) == 1 )
		cl_kart_color.SetValue( i );
	else if ( !Q_strcmp( pszCommand, "driver_prev" ) )
		ChangeDriver( -1 );
	else if ( !Q_strcmp( pszCommand, "driver_next" ) )
		ChangeDriver( 1 );
	else if ( !Q_strcmp( pszCommand, "done" ) )
		Close();
	else
		BaseClass::OnCommand( pszCommand );
}

void CKartSelectPanel::OnKeyCodePressed( KeyCode code )
{
	// The panel has the keyboard, so the key that opened it arrives here.
	if ( code == KEY_ENTER || code == KEY_XBUTTON_B || ( code != BUTTON_CODE_INVALID && code == m_iToggleKey ) )
	{
		Close();
		return;
	}

	BaseClass::OnKeyCodePressed( code );
}

CON_COMMAND( kart_select, "Pick your kart, its color and its driver." )
{
	const bool bInMenu = enginevgui->IsGameUIVisible() || !engine->IsInGame();

	CKartSelectPanel *pOld = s_hKartSelect.Get();
	if ( pOld )
	{
		// One left open in a menu that was closed since is out of sight: replace it.
		const bool bClose = pOld->IsInMenu() == bInMenu;
		pOld->SetVisible( false );
		pOld->MarkForDeletion();
		s_hKartSelect = NULL;
		if ( bClose )
			return;
	}

	s_hKartSelect = new CKartSelectPanel( bInMenu );
	s_hKartSelect->Activate();
}
