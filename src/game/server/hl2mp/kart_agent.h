//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Agent karts and the race state as JSON, for scripts that play the
//			game on a headless server (tools/kartsdk, docs/agent-sdk.md).
//
//			An agent kart is a fake client like a kart bot, but its usercmd
//			comes from the kart_agent_input console command instead of the bot
//			AI. All of it is off unless the server was started with -kartagent:
//			the commands don't exist then, and no kart is ever an agent.
//
//=============================================================================//

#ifndef KART_AGENT_H
#define KART_AGENT_H
#ifdef _WIN32
#pragma once
#endif

class CBasePlayer;

// True when the server was started with -kartagent.
bool KartAgent_IsEnabled( void );

// True for a fake client driven by kart_agent_input (never without -kartagent).
bool KartAgent_IsAgent( CBasePlayer *pPlayer );

// Agent karts in the game.
int KartAgent_Count( void );

// The race flow asks while it waits for karts. HoldsGrid: the countdown must
// not start yet (an agent kart isn't ready, or kart_agent_hold is set and
// nobody said go). GridReleased: kart_agent_ready let the grid go, so the
// countdown starts at once, as when every person has sent the ready signal.
bool KartAgent_HoldsGrid( void );
bool KartAgent_GridReleased( void );

#endif // KART_AGENT_H
