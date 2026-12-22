//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "c_func_monitor.h"
#include "view_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

class C_FuncMonitor : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_FuncMonitor, C_BaseEntity );
	DECLARE_CLIENTCLASS();

// C_BaseEntity.
public:
	C_FuncMonitor();
	~C_FuncMonitor();

	virtual bool	ShouldDraw();

	C_FuncMonitor	*m_pNext;
};

static C_EntityClassList<C_FuncMonitor> g_FuncMonitorList;
template<> C_FuncMonitor *C_EntityClassList<C_FuncMonitor>::m_pClassList = NULL;

IMPLEMENT_CLIENTCLASS_DT( C_FuncMonitor, DT_FuncMonitor, CFuncMonitor )
END_RECV_TABLE()

C_FuncMonitor::C_FuncMonitor()
{
	g_FuncMonitorList.Insert( this );
}

C_FuncMonitor::~C_FuncMonitor()
{
	g_FuncMonitorList.Remove( this );
}

bool IsFuncMonitorInView( const CViewSetup &view )
{
	C_FuncMonitor *pMonitor = g_FuncMonitorList.m_pClassList;
	if ( !pMonitor )
		return false;

	Frustum_t frustum;
	GeneratePerspectiveFrustum( view.origin, view.angles, view.zNear, view.zFar, view.fov, view.m_flAspectRatio, frustum );

	for ( ; pMonitor != NULL; pMonitor = pMonitor->m_pNext )
	{
		if ( pMonitor->IsDormant() || pMonitor->IsEffectActive( EF_NODRAW ) )
			continue;

		Vector vecMins, vecMaxs;
		pMonitor->GetRenderBoundsWorldspace( vecMins, vecMaxs );
		if ( !R_CullBox( vecMins, vecMaxs, frustum ) )
			return true;
	}

	return false;
}

bool C_FuncMonitor::ShouldDraw()
{
	return true;
}
