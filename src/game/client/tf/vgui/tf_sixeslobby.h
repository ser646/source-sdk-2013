//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose:	Sixes Patch #4 - role lobby VGUI panel. Shown to joining players
//			in place of the classic team selection screen when both
//			sixes_enabled and sixes_lobby are on (see the team_ui_setup
//			hook in tf_player.cpp).
//
//=============================================================================//

#ifndef TF_SIXESLOBBY_H
#define TF_SIXESLOBBY_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Frame.h>
#include "game/client/iviewport.h"
#include "tf_shareddefs.h"
#include "sixes_roles.h"

//-----------------------------------------------------------------------------
// Purpose: Role selection lobby. Clicking a role button issues
//			'sixes_select_role <id>' (the server-authoritative path verified
//			in Patch #3); the server picks the team (keeps the current one or
//			auto-assigns, respecting sixes_max_per_team). Slot occupancy is
//			read from the replicated sixes_slot_map cvar - on the LAN host the
//			client reads live state in-process, no usermessage sync needed for
//			the MVP. The panel closes itself once the local player lands on a
//			playing team; it stays open (with a centre-screen rejection
//			message) when the server refuses the pick.
//-----------------------------------------------------------------------------
class CTFSixesLobbyPanel : public vgui::Frame, public IViewPortPanel
{
	DECLARE_CLASS_SIMPLE( CTFSixesLobbyPanel, vgui::Frame );

public:
	CTFSixesLobbyPanel( IViewPort *pViewPort );
	virtual ~CTFSixesLobbyPanel( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnCommand( const char *command );

	// IViewPortPanel overrides
	virtual const char *GetName( void ) { return PANEL_SIXES_LOBBY; }
	virtual void SetData( KeyValues *data ) { return; }
	virtual void Reset( void ) { Update(); }
	virtual void Update( void );
	virtual bool NeedsUpdate( void ) { return true; }	// refresh occupancy every tick while visible
	virtual bool HasInputElements( void ) { return true; }
	virtual void ShowPanel( bool bShow );

	// both vgui::Frame and IViewPortPanel declare these, so pass them through to vgui
	vgui::VPANEL GetVPanel( void ) { return BaseClass::GetVPanel(); }
	virtual bool IsVisible( void ) { return BaseClass::IsVisible(); }
	virtual void SetParent( vgui::VPANEL parent ) { BaseClass::SetParent( parent ); }

	virtual GameActionSet_t GetPreferredActionSet( void ) { return GAME_ACTION_SET_MENUCONTROLS; }

private:
	void BuildControls( void );
	void RefreshOccupancy( void );

	// Re-asserts the Sixes palette on every control. vgui applies schemes lazily and
	// Button::ApplySchemeSettings pulls Button.* colors from TF2's ClientScheme (light
	// BgColor, orange-red ArmedBgColor), overriding anything set in the constructor -
	// so this must run after scheme application as well as at build time.
	void ApplySixesColors( void );

	// Clears stale ARMED/SELECTED flags (live capture showed a role button stuck in
	// the armed state with no cursor over it) and raises the frame above TF2 HUD
	// overlays that would otherwise draw through the panel.
	void ClearButtonStates( void );

	IViewPort	*m_pViewPort;
	vgui::Label	*m_pHeaderLabel;
	vgui::Label	*m_pStatusLabel;
	vgui::Button *m_aRoleButtons[ SIXES_ROLE_COUNT ];
	vgui::Button *m_pSpectateButton;

	// Auto-close guard: only close the panel once the local player joins a team
	// if it was opened while he was still team-less (a re-open for an already-
	// teamed player is a deliberate role swap and must stay up).
	bool	m_bCloseWhenTeamed;
};

#endif // TF_SIXESLOBBY_H