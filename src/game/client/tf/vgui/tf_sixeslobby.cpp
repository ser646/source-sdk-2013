//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose:	Sixes Patch #4 - role lobby VGUI panel implementation. See tf_sixeslobby.h.
//
//=============================================================================//

#include "cbase.h"
#include <vgui/IScheme.h>
#include "tf_sixeslobby.h"
#include "baseviewport.h"
#include "c_tf_player.h"
#include "tf_gamerules.h"

//-----------------------------------------------------------------------------
// Fixed layout constants (pixel values, re-centred every tick - no .res file)
//-----------------------------------------------------------------------------
static const int LOBBY_W = 430;
static const int LOBBY_H = 500;
static const int LOBBY_MARGIN = 20;

static const Color kWhite( 235, 235, 235 );
static const Color kGrey( 165, 165, 165 );

// Opaque panel background. vgui defaults the frame fill to transparent, which
// let the game world bleed through on live capture; TF2-style dark charcoal.
static const Color kPanelBg( 34, 35, 39, 255 );

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CTFSixesLobbyPanel::CTFSixesLobbyPanel( IViewPort *pViewPort ) : BaseClass( NULL, PANEL_SIXES_LOBBY )
{
	m_pViewPort = pViewPort;

	// The stock TF class-selection frame is promoted to the VGUI popup layer.
	// Do the same here so the role lobby is not hidden behind the client HUD
	// composition layer while still remaining parented to the viewport.
	MakePopup();

	// load the scheme early so BuildControls() below picks up its fonts/colours
	SetScheme( "ClientScheme" );

	SetTitleBarVisible( false );
	SetMinimizeButtonVisible( false );
	SetMaximizeButtonVisible( false );
	SetCloseButtonVisible( false );
	SetSizeable( false );
	SetMoveable( false );
	SetVisible( false );
	SetKeyBoardInputEnabled( true );
	SetMouseInputEnabled( true );

	m_pHeaderLabel = NULL;
	m_pStatusLabel = NULL;
	m_pSpectateButton = NULL;
	for ( int i = 0; i < SIXES_ROLE_COUNT; i++ )
		m_aRoleButtons[ i ] = NULL;

	m_bCloseWhenTeamed = false;

	SetSize( LOBBY_W, LOBBY_H );
	SetBgColor( kPanelBg );

	BuildControls();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CTFSixesLobbyPanel::~CTFSixesLobbyPanel( void )
{
}

//-----------------------------------------------------------------------------
// Purpose: Nothing scheme-driven beyond the base; all controls are built in the
//          constructor with explicit fonts/positions.
//-----------------------------------------------------------------------------
void CTFSixesLobbyPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	// Scheme application happens after the constructor (SetScheme only records the
	// handle), and Button::ApplySchemeSettings overwrites our explicit colors with
	// TF2 scheme values here. Re-assert the Sixes palette + opaque background now.
	ApplySixesColors();
	SetBgColor( kPanelBg );
	Repaint();
}

//-----------------------------------------------------------------------------
// Purpose: (Re)apply the explicit Sixes color palette to every control. All vgui
//          setters are equality-guarded, so repeated calls are cheap no-ops.
//-----------------------------------------------------------------------------
void CTFSixesLobbyPanel::ApplySixesColors( void )
{
	if ( m_pHeaderLabel )
		m_pHeaderLabel->SetFgColor( kWhite );

	if ( m_pStatusLabel )
		m_pStatusLabel->SetFgColor( kGrey );

	for ( int i = 0; i < SIXES_ROLE_COUNT; i++ )
	{
		if ( !m_aRoleButtons[ i ] )
			continue;

		m_aRoleButtons[ i ]->SetDefaultColor( kWhite, Color( 60, 60, 60 ) );
		m_aRoleButtons[ i ]->SetArmedColor( Color( 255, 190, 60 ), Color( 90, 70, 30 ) );
		m_aRoleButtons[ i ]->SetDepressedColor( kWhite, Color( 80, 80, 80 ) );
	}

	if ( m_pSpectateButton )
	{
		m_pSpectateButton->SetDefaultColor( kGrey, Color( 45, 45, 45 ) );
		m_pSpectateButton->SetArmedColor( kWhite, Color( 70, 70, 70 ) );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Kill stale ARMED/SELECTED flags on the buttons and raise the frame.
//          Live capture showed a role button stuck in the orange armed state with
//          no cursor near it (stray enter event during panel placement), and TF2's
//          unassigned-player HUD hints can draw over the panel otherwise.
//-----------------------------------------------------------------------------
void CTFSixesLobbyPanel::ClearButtonStates( void )
{
	for ( int i = 0; i < SIXES_ROLE_COUNT; i++ )
	{
		if ( m_aRoleButtons[ i ] )
		{
			m_aRoleButtons[ i ]->SetArmed( false );
			m_aRoleButtons[ i ]->SetSelected( false );
		}
	}

	if ( m_pSpectateButton )
	{
		m_pSpectateButton->SetArmed( false );
		m_pSpectateButton->SetSelected( false );
	}

	MoveToFront();
}

//-----------------------------------------------------------------------------
// Purpose: Create every control by hand (no .res resource in this MVP).
//          Role buttons carry their sixes_select_role command; the panel itself
//          is the action-signal target, so clicks land in OnCommand().
//-----------------------------------------------------------------------------
void CTFSixesLobbyPanel::BuildControls( void )
{
	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( GetScheme() );
	vgui::HFont hFont = pScheme->GetFont( "Default", false );

	m_pHeaderLabel = new vgui::Label( this, "header_label", "SIXES  -  ROLE LOBBY" );
	m_pHeaderLabel->SetFont( hFont );
	m_pHeaderLabel->SetPos( LOBBY_MARGIN, 16 );
	m_pHeaderLabel->SetSize( LOBBY_W - ( LOBBY_MARGIN * 2 ), 24 );

	m_pStatusLabel = new vgui::Label( this, "status_label", "" );
	m_pStatusLabel->SetFont( hFont );
	m_pStatusLabel->SetPos( LOBBY_MARGIN, 48 );
	m_pStatusLabel->SetSize( LOBBY_W - ( LOBBY_MARGIN * 2 ), 18 );

	for ( int i = 0; i < SIXES_ROLE_COUNT; i++ )
	{
		char szName[ 32 ];
		Q_snprintf( szName, sizeof( szName ), "role_button_%d", i );

		// VarArgs uses a single static buffer - keep each result in its own storage.
		const char *pszCommand = VarArgs( "sixes_select_role %s", g_aSixesRoles[ i ].m_pszId );

		m_aRoleButtons[ i ] = new vgui::Button( this, szName, g_aSixesRoles[ i ].m_pszDisplayName, this, pszCommand );
		m_aRoleButtons[ i ]->SetFont( hFont );

		int y = 74 + i * 58;
		m_aRoleButtons[ i ]->SetPos( LOBBY_MARGIN, y );
		m_aRoleButtons[ i ]->SetSize( LOBBY_W - ( LOBBY_MARGIN * 2 ), 50 );
	}

	m_pSpectateButton = new vgui::Button( this, "spectate_button", "Watch as spectator instead", this, "sixes_lobby_spectate" );
	m_pSpectateButton->SetFont( hFont );

	int spectateW = 240;
	m_pSpectateButton->SetPos( ( LOBBY_W - spectateW ) / 2, LOBBY_H - 48 );
	m_pSpectateButton->SetSize( spectateW, 36 );

	ApplySixesColors();
}

//-----------------------------------------------------------------------------
// Purpose: Re-read the replicated slot map and reflect availability on the
//          role buttons (a role is only taken out of action when BOTH teams'
//          slots for it are filled - the server auto-picks whichever team has
//          an opening). Also keeps the status line current.
//-----------------------------------------------------------------------------
void CTFSixesLobbyPanel::RefreshOccupancy( void )
{
	if ( !m_pStatusLabel )
		return;

	int iRedTaken = 0;
	int iBlueTaken = 0;
	bool aTeamTaken[ 2 ][ SIXES_ROLE_COUNT ];
	memset( aTeamTaken, 0, sizeof( aTeamTaken ) );

	// Layout published by the server (SixesPublishSlotMap): RED slots first in
	// role order, then BLUE - index (iTeam - TF_TEAM_RED) * SIXES_ROLE_COUNT + role.
	const char *pMap = TFGameRules() ? TFGameRules()->GetSixesSlotMap() : NULL;
	if ( pMap && strlen( pMap ) == (unsigned) ( SIXES_ROLE_COUNT * 2 ) )
	{
		for ( int i = 0; i < SIXES_ROLE_COUNT; i++ )
		{
			if ( pMap[ i ] == 'T' )				// RED block
				aTeamTaken[ 0 ][ i ] = true;
			if ( pMap[ SIXES_ROLE_COUNT + i ] == 'T' )	// BLUE block
				aTeamTaken[ 1 ][ i ] = true;
		}

		for ( int t = 0; t < 2; t++ )
			for ( int i = 0; i < SIXES_ROLE_COUNT; i++ )
			{
				int *pCount = ( t == 0 ) ? &iRedTaken : &iBlueTaken;
				*pCount += aTeamTaken[ t ][ i ] ? 1 : 0;
			}
	}

	int iMaxPerTeam = TFGameRules() ? TFGameRules()->GetSixesMaxPerTeam() : 6;
	if ( iMaxPerTeam <= 0 )
		iMaxPerTeam = 6;

	for ( int i = 0; i < SIXES_ROLE_COUNT; i++ )
	{
		bool bTaken = aTeamTaken[ 0 ][ i ] && aTeamTaken[ 1 ][ i ];
		if ( m_aRoleButtons[ i ] )
			m_aRoleButtons[ i ]->SetEnabled( !bTaken );
	}

	m_pStatusLabel->SetText( VarArgs( "RED %d/%d    BLUE %d/%d - your team is picked automatically", iRedTaken, iMaxPerTeam, iBlueTaken, iMaxPerTeam ) );
}

//-----------------------------------------------------------------------------
// Purpose: Keep the window centred and refresh live state while visible. The
//          viewport calls this every tick (NeedsUpdate() == true).
//-----------------------------------------------------------------------------
void CTFSixesLobbyPanel::Update( void )
{
	SetPos( ( ScreenWidth() - LOBBY_W ) / 2, ( ScreenHeight() - LOBBY_H ) / 2 );

	RefreshOccupancy();

	C_TFPlayer *pLocal = C_TFPlayer::GetLocalTFPlayer();
	if ( pLocal && m_bCloseWhenTeamed )
	{
		int nTeam = pLocal->GetTeamNumber();
		if ( nTeam == TF_TEAM_RED || nTeam == TF_TEAM_BLUE )
		{
			// Close through the viewport so its active/previous-panel bookkeeping
			// is updated as well as this frame's visibility.
			if ( m_pViewPort )
				m_pViewPort->ShowPanel( this, false );
			else
				ShowPanel( false );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Show/hide entry point from the viewport. Records whether we should
//          auto-close once the player lands on a team (normal join flow), then
//          refreshes content before making ourselves visible.
//-----------------------------------------------------------------------------
void CTFSixesLobbyPanel::ShowPanel( bool bShow )
{
	if ( bShow )
	{
		C_TFPlayer *pLocal = C_TFPlayer::GetLocalTFPlayer();
		m_bCloseWhenTeamed = pLocal &&
			( pLocal->GetTeamNumber() == TEAM_UNASSIGNED || pLocal->GetTeamNumber() == TEAM_SPECTATOR );

		ApplySixesColors();
		ClearButtonStates();

		Update();
		// Match the stock team/class/MOTD frames: Activate() raises the frame,
		// focuses its controls and makes it visible on the active VGUI layer.
		Activate();
	}
	else
	{
		SetVisible( false );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Command sink for the hand-built buttons. Role picks go straight to
//          the server. In the initial join flow, success closes the panel once
//          the player reaches RED/BLU; an already-assigned player keeps it open
//          to make another role change. Refusals leave it open and show feedback.
//          Esc/cancel simply dismisses the lobby - the player stays spectator.
//-----------------------------------------------------------------------------
void CTFSixesLobbyPanel::OnCommand( const char *command )
{
	if ( !command )
		return;

	if ( Q_stricmp( command, "vguicancel" ) == 0 )
	{
		if ( m_pViewPort )
			m_pViewPort->ShowPanel( this, false );
		else
			ShowPanel( false );
		return;
	}

	if ( Q_strstr( command, "sixes_select_role" ) == command )
	{
		engine->ClientCmd( command );
		return;
	}

	if ( Q_stricmp( command, "sixes_lobby_spectate" ) == 0 )
	{
		engine->ClientCmd( "jointeam spectate" );
		if ( m_pViewPort )
			m_pViewPort->ShowPanel( this, false );
		else
			ShowPanel( false );
		return;
	}

	BaseClass::OnCommand( command );
}