//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Speed streaks: faint lines that rush outwards at the screen edges when
//			the local player's kart nears top speed, stronger in a boost. Drawn over
//			the 3D view and under the HUD.
//
//=============================================================================//
#include "cbase.h"
#include "c_hl2mp_player.h"
#include "ScreenSpaceEffects.h"
#include "ivrenderview.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imesh.h"
#include "vstdlib/random.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static ConVar cl_kart_speed_streaks( "cl_kart_speed_streaks", "1", FCVAR_ARCHIVE, "Strength of the streaks at the screen edges near top speed in a kart, 0 is off. cl_kart_camera_effects 0 turns them off too.", true, 0.0f, true, 2.0f );

#define KART_STREAK_COUNT		40
#define KART_STREAK_MIN_SPEED	0.9f	// fraction of top speed the first streaks show at
#define KART_STREAK_MAX_SPEED	1.3f	// all of them: a mini-turbo's speed (kart_boost_scale)
#define KART_STREAK_ALPHA		0.45f	// of the brightest point at cl_kart_speed_streaks 1

// Where a streak's tip starts and ends its run: 0 is the middle of the screen, 1 its
// edge in the streak's direction.
#define KART_STREAK_START		0.8f
#define KART_STREAK_END			1.25f

class CKartSpeedStreaks : public IScreenSpaceEffect
{
public:
	CKartSpeedStreaks() : m_bEnabled( true ) {}

	virtual void Init( void ) { m_Material.Init( "effects/kart_speed_streak", TEXTURE_GROUP_CLIENT_EFFECTS ); }
	virtual void Shutdown( void ) { m_Material.Shutdown(); }
	virtual void SetParameters( KeyValues *params ) {}
	virtual void Enable( bool bEnable ) { m_bEnabled = bEnable; }
	virtual bool IsEnabled( void ) { return m_bEnabled; }
	virtual void Render( int x, int y, int w, int h );

private:
	void DrawStreak( CMeshBuilder &meshBuilder, int iStreak, float flAlpha, int w, int h );

	bool				m_bEnabled;
	CMaterialReference	m_Material;
};

ADD_SCREENSPACE_EFFECT( CKartSpeedStreaks, kart_speed_streaks );

//-----------------------------------------------------------------------------
// Purpose: Draws the streaks for the speed the chase camera saw this frame.
//-----------------------------------------------------------------------------
void CKartSpeedStreaks::Render( int x, int y, int w, int h )
{
	if ( !m_bEnabled || !m_Material.IsValid() || w <= 0 || h <= 0 )
		return;

	C_HL2MP_Player *pPlayer = ToHL2MPPlayer( C_BasePlayer::GetLocalPlayer() );
	if ( !pPlayer )
		return;

	// Some other camera (a point_viewcontrol) has the view.
	if ( render->GetViewEntity() > gpGlobals->maxClients )
		return;

	float flAmount = RemapValClamped( pPlayer->GetKartStreakSpeed(), KART_STREAK_MIN_SPEED, KART_STREAK_MAX_SPEED, 0.0f, 1.0f );
	float flAlpha = cl_kart_speed_streaks.GetFloat() * KART_STREAK_ALPHA;
	if ( flAmount <= 0.0f || flAlpha <= 0.0f )
		return;

	CMatRenderContextPtr pRenderContext( materials );

	// The scene's exposure is already applied.
	Vector vecToneMapping = pRenderContext->GetToneMappingScaleLinear();
	pRenderContext->SetToneMappingScaleLinear( Vector( 1.0f, 1.0f, 1.0f ) );

	// Identity matrices: positions run from -1 to 1 over the screen.
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();
	pRenderContext->MatrixMode( MATERIAL_VIEW );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();
	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();

	pRenderContext->Bind( m_Material );
	IMesh *pMesh = pRenderContext->GetDynamicMesh();

	// Faster means more streaks, the last one fading in.
	float flStreaks = flAmount * KART_STREAK_COUNT;
	int nStreaks = MIN( (int)ceilf( flStreaks ), KART_STREAK_COUNT );

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_TRIANGLES, nStreaks * 4 );
	for ( int i = 0; i < nStreaks; i++ )
	{
		DrawStreak( meshBuilder, i, flAlpha * MIN( flStreaks - i, 1.0f ), w, h );
	}
	meshBuilder.End();
	pMesh->Draw();

	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PopMatrix();
	pRenderContext->MatrixMode( MATERIAL_VIEW );
	pRenderContext->PopMatrix();
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PopMatrix();

	pRenderContext->SetToneMappingScaleLinear( vecToneMapping );
}

//-----------------------------------------------------------------------------
// Purpose: One streak, a thin kite along a line out of the screen's middle: opaque
//			at its widest point and clear at both tips and sides. Each run outwards
//			takes a new random line, seeded by the streak and the run, so there is
//			no state to keep.
//-----------------------------------------------------------------------------
void CKartSpeedStreaks::DrawStreak( CMeshBuilder &meshBuilder, int iStreak, float flAlpha, int w, int h )
{
	CUniformRandomStream random;
	random.SetSeed( iStreak + 1 );
	double flRuns = gpGlobals->curtime * random.RandomFloat( 1.8f, 2.8f ) + random.RandomFloat( 0.0f, 1.0f );
	int nRun = (int)flRuns;
	float flPhase = (float)( flRuns - nRun );

	random.SetSeed( nRun * KART_STREAK_COUNT + iStreak + 1 );
	float flAngle = random.RandomFloat( 0.0f, 2.0f * M_PI_F );
	float flLength = random.RandomFloat( 0.15f, 0.3f );
	float flHalfWidth = random.RandomFloat( 1.5f, 3.5f ) * h / 1080.0f;

	// From the middle of the screen to its edge, in pixels, y up.
	float flCos = cosf( flAngle );
	float flSin = sinf( flAngle );
	float flToEdge = 0.5f / MAX( fabsf( flCos ), fabsf( flSin ) );
	Vector2D vecOut( flCos * flToEdge * w, flSin * flToEdge * h );
	Vector2D vecSide( -vecOut.y, vecOut.x );
	Vector2DNormalize( vecSide );
	vecSide *= flHalfWidth;

	float flHead = Lerp( flPhase, KART_STREAK_START, KART_STREAK_END );
	Vector2D vecWide = vecOut * ( flHead - flLength * 0.3f );
	Vector2D vecTail = vecOut * ( flHead - flLength );
	Vector2D vecTip = vecOut * flHead;
	Vector2D vecSides[2] = { vecWide + vecSide, vecWide - vecSide };

	// Fades in and out over the run, so nothing pops.
	int nAlpha = (int)( 255.0f * clamp( flAlpha * sinf( flPhase * M_PI_F ), 0.0f, 1.0f ) );

	Vector2D vecToClip( 2.0f / w, 2.0f / h );
	const Vector2D *pEnds[2] = { &vecTail, &vecTip };
	for ( int i = 0; i < 4; i++ )
	{
		const Vector2D *pCorners[3] = { &vecWide, &vecSides[i & 1], pEnds[i >> 1] };
		for ( int j = 0; j < 3; j++ )
		{
			meshBuilder.Position3f( pCorners[j]->x * vecToClip.x, pCorners[j]->y * vecToClip.y, 0.0f );
			meshBuilder.Color4ub( 255, 255, 255, j == 0 ? nAlpha : 0 );
			meshBuilder.TexCoord2f( 0, 0.5f, 0.5f );
			meshBuilder.AdvanceVertex();
		}
	}
}
