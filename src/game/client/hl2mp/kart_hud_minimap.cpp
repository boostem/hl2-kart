//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Kart minimap, right edge: the track outline with the finish line
//			and a dot per kart in its color, the local kart ringed in amber
//			and on top. See docs/hud-style.md for the look.
//
//			The outline comes with the game rules (GetKartTrackPoint), sent
//			once per map. It is turned to fit the panel best and drawn into a
//			texture once, so a frame only draws that and two or three quads
//			per kart. Karts in the PVS are drawn where they are; the others
//			ease towards the position the game rules send for them
//			(GetKartMapPos).
//
//=============================================================================//

#include "cbase.h"
#include "kart_hud_base.h"
#include "c_hl2mp_player.h"
#include "hl2mp_gamerules.h"
#include "kart_race_shared.h"
#include "kart_shareddefs.h"
#include <vgui/ISurface.h>
#include "tier0/vprof.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

static ConVar cl_kart_minimap( "cl_kart_minimap", "1", FCVAR_ARCHIVE, "Draw the minimap on the kart race HUD." );

// Outline of lines and dots, as a fraction of the screen height (docs/hud-style.md).
#define KART_MINIMAP_OUTLINE		0.004f

// Finish line across the track, in track line widths: its length and thickness.
#define KART_MINIMAP_FINISH_LENGTH	2.8f
#define KART_MINIMAP_FINISH_WIDE	0.6f

// How fast a dot outside the PVS closes in on its networked position (1/s),
// and the distance from which it jumps there (a respawn), in units.
#define KART_MINIMAP_EASE_RATE		8.0f
#define KART_MINIMAP_JUMP_DIST		1024.0f

// A turned track has to fit this much bigger than an unturned one.
#define KART_MINIMAP_TURN_GAIN		1.05f

class CKartMinimap : public CKartHudElement
{
	DECLARE_CLASS_SIMPLE( CKartMinimap, CKartHudElement );

public:
	CKartMinimap( const char *pElementName );
	virtual ~CKartMinimap();

	virtual void	Reset( void );
	virtual bool	ShouldDraw( void );
	virtual void	ApplySchemeSettings( IScheme *pScheme );
	virtual void	Paint( void );

private:
	// Rebuilds the textures when the track, the panel or the scheme changed.
	void		UpdateTextures( void );
	void		FitTrack( const Vector2D *pPoints, int nPoints, int iFinish, float flMargin );
	void		DrawTrackTexture( const Vector2D *pPoints, int nPoints, int iFinish, const Vector2D &vecFinish );
	void		DrawDotTexture( void );

	Vector2D	WorldToPanel( const Vector2D &vecPos ) const;

	// Moves m_vecKarts[iPlayer] on; false when the kart isn't on the track.
	bool		UpdateKart( int iPlayer );
	void		DrawKart( int iPlayer, bool bLocal );
	void		DrawDisc( const Vector2D &vecCenter, float flRadius, Color col );

	CPanelAnimationVarAliasType( float, m_flLineWide, "line_wide", "5", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flDotSize, "dot_size", "7", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flLocalDotSize, "local_dot_size", "10", "proportional_float" );

	Color		m_InkColor;
	Color		m_LineColor;
	Color		m_LocalColor;

	// What the textures were made for.
	bool		m_bDirty;
	int			m_nTrackPoints;
	int			m_nTrackFinish;
	int			m_Track[KART_MAP_MAX_TRACK_POINTS];
	int			m_nTextureWide;
	int			m_nTextureTall;

	int			m_iTrackTexture;
	float		m_flTrackS, m_flTrackT;		// texture coordinates of the panel's far corner
	int			m_iDotTexture;
	float		m_flDotTextureScale;		// texture half size / radius of the disc in it
	float		m_flOutline;

	// World to panel: turn, scale and flip y, then move.
	Vector2D	m_vecAxisX;
	Vector2D	m_vecAxisY;
	Vector2D	m_vecOffset;

	Vector2D	m_vecKarts[MAX_PLAYERS_ARRAY_SAFE];		// world position drawn
	bool		m_bKartShown[MAX_PLAYERS_ARRAY_SAFE];
};

DECLARE_HUDELEMENT( CKartMinimap );

CKartMinimap::CKartMinimap( const char *pElementName ) : BaseClass( pElementName, "KartMinimap" )
{
	m_bDirty = true;
	m_nTrackPoints = 0;
	m_nTrackFinish = 0;
	m_nTextureWide = m_nTextureTall = 0;
	m_iTrackTexture = m_iDotTexture = -1;
	m_flTrackS = m_flTrackT = 1.0f;
	m_flDotTextureScale = 1.0f;
	m_flOutline = 1.0f;
	m_vecAxisX.Init();
	m_vecAxisY.Init();
	m_vecOffset.Init();
	V_memset( m_Track, 0, sizeof( m_Track ) );
	V_memset( m_bKartShown, 0, sizeof( m_bKartShown ) );
}

CKartMinimap::~CKartMinimap()
{
	if ( surface() )
	{
		if ( m_iTrackTexture != -1 )
		{
			surface()->DestroyTextureID( m_iTrackTexture );
		}
		if ( m_iDotTexture != -1 )
		{
			surface()->DestroyTextureID( m_iDotTexture );
		}
	}
}

void CKartMinimap::Reset( void )
{
	V_memset( m_bKartShown, 0, sizeof( m_bKartShown ) );
}

bool CKartMinimap::ShouldDraw( void )
{
	return cl_kart_minimap.GetBool() && HL2MPRules() && HL2MPRules()->GetKartTrackPointCount() >= 3 && BaseClass::ShouldDraw();
}

void CKartMinimap::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_InkColor = GetKartColor( pScheme, "KartInk", Color( 16, 20, 28, 255 ) );
	m_LineColor = GetKartColor( pScheme, "KartWhite" );
	m_LocalColor = GetKartColor( pScheme, "KartAmber" );
	m_bDirty = true;
}

void CKartMinimap::Paint( void )
{
	VPROF( "CKartMinimap::Paint" );

	if ( !HL2MPRules() )
		return;

	UpdateTextures();
	if ( m_iTrackTexture == -1 )
		return;

	surface()->DrawSetColor( 255, 255, 255, 255 );
	surface()->DrawSetTexture( m_iTrackTexture );
	surface()->DrawTexturedSubRect( 0, 0, m_nTextureWide, m_nTextureTall, 0.0f, 0.0f, m_flTrackS, m_flTrackT );

	surface()->DrawSetTexture( m_iDotTexture );
	int iLocal = GetLocalPlayerIndex();
	for ( int i = 1; i <= gpGlobals->maxClients && i < MAX_PLAYERS_ARRAY_SAFE; i++ )
	{
		if ( UpdateKart( i ) && i != iLocal )
		{
			DrawKart( i, false );
		}
	}

	if ( iLocal > 0 && iLocal < MAX_PLAYERS_ARRAY_SAFE && m_bKartShown[iLocal] )
	{
		DrawKart( iLocal, true );
	}
}

bool CKartMinimap::UpdateKart( int iPlayer )
{
	int nMapPos = HL2MPRules()->GetKartMapPos( iPlayer );
	if ( !nMapPos )
	{
		m_bKartShown[iPlayer] = false;
		return false;
	}

	Vector2D &vecKart = m_vecKarts[iPlayer];
	C_BasePlayer *pPlayer = UTIL_PlayerByIndex( iPlayer );
	if ( pPlayer && !pPlayer->IsDormant() )
	{
		vecKart = pPlayer->GetAbsOrigin().AsVector2D();
	}
	else
	{
		Vector2D vecTarget = KartMapPosDecode( nMapPos );
		Vector2D vecDelta = vecTarget - vecKart;
		if ( !m_bKartShown[iPlayer] || vecDelta.LengthSqr() > Square( KART_MINIMAP_JUMP_DIST ) )
		{
			vecKart = vecTarget;
		}
		else
		{
			vecKart += vecDelta * ( 1.0f - expf( -KART_MINIMAP_EASE_RATE * gpGlobals->frametime ) );
		}
	}

	m_bKartShown[iPlayer] = true;
	return true;
}

void CKartMinimap::DrawKart( int iPlayer, bool bLocal )
{
	// A kart off the track (or a map whose line leaves some of it out) stays on the panel's edge.
	float flRadius = 0.5f * ( bLocal ? m_flLocalDotSize : m_flDotSize );
	float flOuter = flRadius + ( bLocal ? 2.0f : 1.0f ) * m_flOutline;
	Vector2D vecPos = WorldToPanel( m_vecKarts[iPlayer] );
	vecPos.x = clamp( vecPos.x, flOuter, MAX( flOuter, m_nTextureWide - flOuter ) );
	vecPos.y = clamp( vecPos.y, flOuter, MAX( flOuter, m_nTextureTall - flOuter ) );

	const color32 &c = g_KartColors[clamp( HL2MPRules()->GetKartMapColor( iPlayer ), 0, KART_COLOR_COUNT - 1 )];
	if ( bLocal )
	{
		DrawDisc( vecPos, flOuter, m_LocalColor );
	}
	DrawDisc( vecPos, flRadius + m_flOutline, m_InkColor );
	DrawDisc( vecPos, flRadius, Color( c.r, c.g, c.b, 255 ) );
}

// A quad with float corners, so slow dots don't move in whole pixels.
void CKartMinimap::DrawDisc( const Vector2D &vecCenter, float flRadius, Color col )
{
	float flHalf = flRadius * m_flDotTextureScale;
	Vertex_t verts[4];
	verts[0].Init( Vector2D( vecCenter.x - flHalf, vecCenter.y - flHalf ), Vector2D( 0, 0 ) );
	verts[1].Init( Vector2D( vecCenter.x + flHalf, vecCenter.y - flHalf ), Vector2D( 1, 0 ) );
	verts[2].Init( Vector2D( vecCenter.x + flHalf, vecCenter.y + flHalf ), Vector2D( 1, 1 ) );
	verts[3].Init( Vector2D( vecCenter.x - flHalf, vecCenter.y + flHalf ), Vector2D( 0, 1 ) );

	surface()->DrawSetColor( col );
	surface()->DrawTexturedPolygon( 4, verts );
}

Vector2D CKartMinimap::WorldToPanel( const Vector2D &vecPos ) const
{
	return Vector2D( DotProduct2D( vecPos, m_vecAxisX ), DotProduct2D( vecPos, m_vecAxisY ) ) + m_vecOffset;
}

//-----------------------------------------------------------------------------
// Purpose: Runs every frame, does something once per map or resolution.
//-----------------------------------------------------------------------------
void CKartMinimap::UpdateTextures( void )
{
	CHL2MPRules *pRules = HL2MPRules();
	int nPoints = clamp( pRules->GetKartTrackPointCount(), 0, KART_MAP_MAX_TRACK_POINTS );

	bool bChanged = m_bDirty || nPoints != m_nTrackPoints || pRules->GetKartTrackFinish() != m_nTrackFinish
		|| GetWide() != m_nTextureWide || GetTall() != m_nTextureTall;
	for ( int i = 0; i < nPoints && !bChanged; i++ )
	{
		bChanged = pRules->GetKartTrackPoint( i ) != m_Track[i];
	}

	if ( !bChanged || nPoints < 3 || GetWide() <= 0 || GetTall() <= 0 )
		return;

	m_bDirty = false;
	m_nTrackPoints = nPoints;
	m_nTrackFinish = pRules->GetKartTrackFinish();
	m_nTextureWide = GetWide();
	m_nTextureTall = GetTall();
	m_flOutline = MAX( 1.0f, floorf( ScreenHeight() * KART_MINIMAP_OUTLINE + 0.5f ) );

	Vector2D points[KART_MAP_MAX_TRACK_POINTS];
	for ( int i = 0; i < nPoints; i++ )
	{
		m_Track[i] = pRules->GetKartTrackPoint( i );
		points[i] = KartMapPosDecode( m_Track[i] );
	}

	// The finish line goes across the outline where that is nearest to it.
	int iFinish = -1;
	Vector2D vecFinish( 0, 0 );
	if ( m_nTrackFinish )
	{
		Vector2D vecLine = KartMapPosDecode( m_nTrackFinish );
		float flBest = FLT_MAX;
		for ( int i = 0; i < nPoints; i++ )
		{
			Vector2D vecClosest;
			CalcClosestPointOnLineSegment2D( vecLine, points[i], points[( i + 1 ) % nPoints], vecClosest );
			float flDist = ( vecClosest - vecLine ).LengthSqr();
			if ( flDist < flBest )
			{
				flBest = flDist;
				iFinish = i;
				vecFinish = vecClosest;
			}
		}
	}

	// Room for the biggest thing centered on the outline: the local dot, or half the finish line.
	float flMargin = MAX( 0.5f * m_flLocalDotSize + 2.0f * m_flOutline, 0.5f * KART_MINIMAP_FINISH_LENGTH * m_flLineWide + m_flOutline ) + 1.0f;
	FitTrack( points, nPoints, iFinish, flMargin );

	for ( int i = 0; i < nPoints; i++ )
	{
		points[i] = WorldToPanel( points[i] );
	}
	DrawTrackTexture( points, nPoints, iFinish, WorldToPanel( vecFinish ) );
	DrawDotTexture();
}

//-----------------------------------------------------------------------------
// Purpose: Finds the turn that fits the track into the panel at the biggest
//			scale. Of that and its half turn, the one that starts upwards.
//-----------------------------------------------------------------------------
void CKartMinimap::FitTrack( const Vector2D *pPoints, int nPoints, int iFinish, float flMargin )
{
	float flRoomX = MAX( 1.0f, m_nTextureWide - 2.0f * flMargin );
	float flRoomY = MAX( 1.0f, m_nTextureTall - 2.0f * flMargin );

	float flBestScore = 0.0f;
	for ( int nDegrees = 0; nDegrees < 180; nDegrees++ )
	{
		// World y points up on the map, panel y down.
		float flSin, flCos;
		SinCos( DEG2RAD( nDegrees ), &flSin, &flCos );
		Vector2D vecAxisX( flCos, -flSin );
		Vector2D vecAxisY( -flSin, -flCos );

		if ( iFinish >= 0 && DotProduct2D( pPoints[( iFinish + 1 ) % nPoints] - pPoints[iFinish], vecAxisY ) > 0.0f )
		{
			vecAxisX = -vecAxisX;
			vecAxisY = -vecAxisY;
		}

		Vector2D vecMin( FLT_MAX, FLT_MAX ), vecMax( -FLT_MAX, -FLT_MAX );
		for ( int i = 0; i < nPoints; i++ )
		{
			Vector2D vecPos( DotProduct2D( pPoints[i], vecAxisX ), DotProduct2D( pPoints[i], vecAxisY ) );
			vecMin = vecMin.Min( vecPos );
			vecMax = vecMax.Max( vecPos );
		}

		Vector2D vecSize = vecMax - vecMin;
		float flScale = MIN( flRoomX / MAX( vecSize.x, 1.0f ), flRoomY / MAX( vecSize.y, 1.0f ) );
		float flScore = ( nDegrees % 90 ) ? flScale : flScale * KART_MINIMAP_TURN_GAIN;
		if ( flScore > flBestScore )
		{
			flBestScore = flScore;
			m_vecAxisX = vecAxisX * flScale;
			m_vecAxisY = vecAxisY * flScale;
			m_vecOffset.x = 0.5f * m_nTextureWide - 0.5f * ( vecMin.x + vecMax.x ) * flScale;
			m_vecOffset.y = 0.5f * m_nTextureTall - 0.5f * ( vecMin.y + vecMax.y ) * flScale;
		}
	}
}

// Lowers pDist, each pixel's distance to the nearest line, by the line from a to b.
static void AddLineDistance( float *pDist, int nWide, int nTall, const Vector2D &a, const Vector2D &b, float flReach )
{
	int x0 = clamp( (int)( MIN( a.x, b.x ) - flReach ), 0, nWide - 1 );
	int x1 = clamp( (int)( MAX( a.x, b.x ) + flReach ) + 1, 0, nWide - 1 );
	int y0 = clamp( (int)( MIN( a.y, b.y ) - flReach ), 0, nTall - 1 );
	int y1 = clamp( (int)( MAX( a.y, b.y ) + flReach ) + 1, 0, nTall - 1 );
	for ( int y = y0; y <= y1; y++ )
	{
		for ( int x = x0; x <= x1; x++ )
		{
			float &flDist = pDist[y * nWide + x];
			flDist = MIN( flDist, CalcDistanceToLineSegment2D( Vector2D( x + 0.5f, y + 0.5f ), a, b ) );
		}
	}
}

// How much of a pixel at flDist from the middle of a round shape is inside it.
static float Coverage( float flDist, float flRadius )
{
	return clamp( flRadius - flDist + 0.5f, 0.0f, 1.0f );
}

static void BlendPixel( Vector &vecColor, const Color &col, float flAmount )
{
	VectorLerp( vecColor, Vector( col.r(), col.g(), col.b() ), flAmount, vecColor );
}

//-----------------------------------------------------------------------------
// Purpose: The outlined track and the finish line on it, anti-aliased, in a
//			texture drawn one to one.
//-----------------------------------------------------------------------------
void CKartMinimap::DrawTrackTexture( const Vector2D *pPoints, int nPoints, int iFinish, const Vector2D &vecFinish )
{
	const int nWide = m_nTextureWide;
	const int nTall = m_nTextureTall;
	const float flLine = 0.5f * m_flLineWide;
	const float flFinish = 0.5f * KART_MINIMAP_FINISH_WIDE * m_flLineWide;

	CUtlVector< float > track, finish;
	track.SetCount( nWide * nTall );
	finish.SetCount( nWide * nTall );
	for ( int i = 0; i < nWide * nTall; i++ )
	{
		track[i] = finish[i] = FLT_MAX;
	}

	for ( int i = 0; i < nPoints; i++ )
	{
		AddLineDistance( track.Base(), nWide, nTall, pPoints[i], pPoints[( i + 1 ) % nPoints], flLine + m_flOutline + 1.0f );
	}

	if ( iFinish >= 0 )
	{
		Vector2D vecDir = pPoints[( iFinish + 1 ) % nPoints] - pPoints[iFinish];
		Vector2DNormalize( vecDir );
		Vector2D vecHalf = Vector2D( -vecDir.y, vecDir.x ) * ( 0.5f * KART_MINIMAP_FINISH_LENGTH * m_flLineWide - flFinish );
		AddLineDistance( finish.Base(), nWide, nTall, vecFinish - vecHalf, vecFinish + vecHalf, flFinish + m_flOutline + 1.0f );
	}

	// Power of two sides, whatever the material system does with others.
	int nTextureWide = SmallestPowerOfTwoGreaterOrEqual( nWide );
	int nTextureTall = SmallestPowerOfTwoGreaterOrEqual( nTall );
	CUtlVector< unsigned char > rgba;
	rgba.SetCount( nTextureWide * nTextureTall * 4 );
	V_memset( rgba.Base(), 0, rgba.Count() );

	for ( int y = 0; y < nTall; y++ )
	{
		for ( int x = 0; x < nWide; x++ )
		{
			float flTrack = track[y * nWide + x];
			float flLineDist = finish[y * nWide + x];

			Vector vecColor( m_InkColor.r(), m_InkColor.g(), m_InkColor.b() );
			BlendPixel( vecColor, m_LineColor, Coverage( flTrack, flLine ) );
			BlendPixel( vecColor, m_InkColor, Coverage( flLineDist, flFinish + m_flOutline ) );
			BlendPixel( vecColor, m_LocalColor, Coverage( flLineDist, flFinish ) );
			float flAlpha = MAX( Coverage( flTrack, flLine + m_flOutline ), Coverage( flLineDist, flFinish + m_flOutline ) );

			unsigned char *pPixel = &rgba[( y * nTextureWide + x ) * 4];
			pPixel[0] = (unsigned char)( vecColor.x + 0.5f );
			pPixel[1] = (unsigned char)( vecColor.y + 0.5f );
			pPixel[2] = (unsigned char)( vecColor.z + 0.5f );
			pPixel[3] = (unsigned char)( flAlpha * 255.0f + 0.5f );
		}
	}

	// A new texture each time: an existing one keeps its first size.
	if ( m_iTrackTexture != -1 )
	{
		surface()->DestroyTextureID( m_iTrackTexture );
	}
	m_iTrackTexture = surface()->CreateNewTextureID( true );
	surface()->DrawSetTextureRGBA( m_iTrackTexture, rgba.Base(), nTextureWide, nTextureTall, true, true );
	m_flTrackS = (float)nWide / nTextureWide;
	m_flTrackT = (float)nTall / nTextureTall;
}

//-----------------------------------------------------------------------------
// Purpose: A white disc the size of the local kart's ring, for every dot.
//-----------------------------------------------------------------------------
void CKartMinimap::DrawDotTexture( void )
{
	float flRadius = 0.5f * m_flLocalDotSize + 2.0f * m_flOutline;
	int nSize = SmallestPowerOfTwoGreaterOrEqual( (int)( 2.0f * flRadius ) + 3 );
	float flHalf = 0.5f * nSize;

	CUtlVector< unsigned char > rgba;
	rgba.SetCount( nSize * nSize * 4 );
	V_memset( rgba.Base(), 255, rgba.Count() );
	for ( int y = 0; y < nSize; y++ )
	{
		for ( int x = 0; x < nSize; x++ )
		{
			float flDist = Vector2D( x + 0.5f - flHalf, y + 0.5f - flHalf ).Length();
			rgba[( y * nSize + x ) * 4 + 3] = (unsigned char)( Coverage( flDist, flRadius ) * 255.0f + 0.5f );
		}
	}

	if ( m_iDotTexture != -1 )
	{
		surface()->DestroyTextureID( m_iDotTexture );
	}
	m_iDotTexture = surface()->CreateNewTextureID( true );
	surface()->DrawSetTextureRGBA( m_iDotTexture, rgba.Base(), nSize, nSize, true, true );
	m_flDotTextureScale = flHalf / flRadius;
}
