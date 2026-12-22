//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: func_monitor screens, for the cameras that feed them.
//
//=============================================================================//

#ifndef C_FUNC_MONITOR_H
#define C_FUNC_MONITOR_H
#ifdef _WIN32
#pragma once
#endif

class CViewSetup;

// True when any visible func_monitor is inside the view's frustum. They all
// show the one _rt_Camera texture, so which camera feeds it doesn't matter.
bool IsFuncMonitorInView( const CViewSetup &view );

#endif // C_FUNC_MONITOR_H
