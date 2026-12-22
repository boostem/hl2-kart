//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: kart_leader_camera on the client. See kart_leader_camera.cpp.
//
//=============================================================================//

#include "cbase.h"
#include "c_point_camera.h"
#include "hl2/c_func_monitor.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

class C_KartLeaderCamera : public C_PointCamera
{
public:
	DECLARE_CLASS( C_KartLeaderCamera, C_PointCamera );
	DECLARE_CLIENTCLASS();

	// It has no model, which the base class takes as nothing to smooth; the
	// view would step along at the server's update rate.
	virtual bool ShouldInterpolate( void ) { return true; }

	// The camera is sent while a screen is in the PVS, which on an open track is
	// nearly always. Only pay for the extra view with a screen in sight.
	virtual bool IsMonitorInView( const CViewSetup &cameraView ) { return IsFuncMonitorInView( cameraView ); }
};

IMPLEMENT_CLIENTCLASS_DT( C_KartLeaderCamera, DT_KartLeaderCamera, CKartLeaderCamera )
END_RECV_TABLE()
