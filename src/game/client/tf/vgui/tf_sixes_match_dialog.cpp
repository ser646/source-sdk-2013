//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Sixes 6v6 matchmaking dialog with 3D class cards.
//          Top row:    Flank Scout, Pocket Scout, Demoman
//          Bottom row: Roamer Soldier, Pocket Soldier, Medic
//          Hovering/clicking a card plays the class taunt on its 3D model.
//
//==============================================================================//

#include "cbase.h"
#include "tf_sixes_match_dialog.h"
#include "ai_activity.h"
#include <vgui/IScheme.h>
#include <vgui/ISurface.h>
#include <vgui/MouseCode.h>
#include "convar.h"
#include "filesystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//-----------------------------------------------------------------------------
// Backend URL (empty = backend not configured; queue UI still works as a stub).
//-----------------------------------------------------------------------------
ConVar sixes_backend_url( "sixes_backend_url", "", FCVAR_ARCHIVE,
	"Sixes matchmaking backend base URL (e.g. https://sixes.example.com)" );

// Taunt played on hover per class. Value is either a number 1..9 (plays
// "taunt0N") or a raw sequence name that exists in the class model (e.g.
// "taunt_laugh", "taunt_dosido_dance", "taunt_xray"). Frame-accurate capture
// sweeps of the retail player models showed that taunt01..taunt04 start prone
// / with a knock-down get-up on scout, soldier and demo (the model "lies
// down" on hover), and medic taunt01..03/06 lean back or hunch; medic has no
// taunt04/05 at all. The defaults below start standing and stay in place.
static ConVar sixes_taunt_scout( "sixes_taunt_scout", "6", 0,
	"Taunt for the scout cards: index 1..9 (taunt0N) or a sequence name" );
static ConVar sixes_taunt_soldier( "sixes_taunt_soldier", "6", 0,
	"Taunt for the soldier cards: index 1..9 (taunt0N) or a sequence name" );
static ConVar sixes_taunt_demo( "sixes_taunt_demo", "6", 0,
	"Taunt for the demoman card: index 1..9 (taunt0N) or a sequence name" );
static ConVar sixes_taunt_medic( "sixes_taunt_medic", "taunt_dosido_dance", 0,
	"Taunt for the medic card: index 1..9 (taunt0N) or a sequence name" );

// Class groups: 0 scout, 1 soldier, 2 demo, 3 medic.
static ConVar *s_pTauntCvars[4] =
{
	&sixes_taunt_scout,
	&sixes_taunt_soldier,
	&sixes_taunt_demo,
	&sixes_taunt_medic,
};

//-----------------------------------------------------------------------------
// Per-role static data. Role indices:
//   0 Flank Scout, 1 Pocket Scout, 2 Roamer Soldier,
//   3 Pocket Soldier, 4 Demoman, 5 Medic
//-----------------------------------------------------------------------------
static const char *s_RoleLabels[CSixesMatchDialog::SIXES_ROLE_COUNT] =
{
	"Flank Scout",
	"Pocket Scout",
	"Roamer Soldier",
	"Pocket Soldier",
	"Demoman",
	"Medic",
};

static const char *s_RolePanelNames[CSixesMatchDialog::SIXES_ROLE_COUNT] =
{
	"SixesRoleFlankScout",
	"SixesRolePocketScout",
	"SixesRoleRoamerSoldier",
	"SixesRolePocketSoldier",
	"SixesRoleDemoman",
	"SixesRoleMedic",
};

static const char *s_RoleModelPaths[CSixesMatchDialog::SIXES_ROLE_COUNT] =
{
	"models/player/scout.mdl",
	"models/player/scout.mdl",
	"models/player/soldier.mdl",
	"models/player/soldier.mdl",
	"models/player/demo.mdl",
	"models/player/medic.mdl",
};

// Idle sequence names as they appear in the retail player models (case matters
// for LookupSequence).
static const char *s_RoleIdleSequences[CSixesMatchDialog::SIXES_ROLE_COUNT] =
{
	"selectionMenu_Idle",   // scout
	"selectionMenu_Idle",   // scout
	"selectionMenu_Idle",   // soldier
	"selectionMenu_Idle",   // soldier
	"selectionmenu_idle",   // demo
	"SelectionMenu_Idle",   // medic
};

// Grid layout: top row = 2x Scout + Demoman, bottom row = 2x Soldier + Medic.
static const int s_iGridTopRow[3]    = { 0, 1, 4 };
static const int s_iGridBottomRow[3] = { 2, 3, 5 };

//-----------------------------------------------------------------------------
// TF2-ish palette (warm dark browns + orange accent).
//-----------------------------------------------------------------------------
static const Color kDialogBg(          24,  20,  17, 245 );
static const Color kDialogBorder(     120,  96,  72, 255 );
static const Color kCardBg(            46,  39,  33, 255 );
static const Color kCardBgSelected(    64,  52,  42, 255 );
static const Color kCardBorder(        96,  78,  60, 255 );
static const Color kCardBorderSelected( 255, 133, 0, 255 ); // GoalOrange
static const Color kTitleColor(       235, 235, 235, 255 );
static const Color kDimColor(         168, 150, 130, 255 );
static const Color kLabelColor(       235, 235, 235, 255 );
static const Color kLabelColorSelected( 255, 133, 0, 255 );

// Card metrics.
static const int kCardWide = 200;
static const int kCardTall = 230;
static const int kCardLabelTall = 36;

//-----------------------------------------------------------------------------
// Purpose: resolve a font from the panel's scheme (main-menu ClientScheme).
//-----------------------------------------------------------------------------
static HFont GetSchemeFont( vgui::Panel *pPanel, const char *pszFontName )
{
	if ( !pPanel )
		return INVALID_FONT;

	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( pPanel->GetScheme() );
	if ( !pScheme )
		return INVALID_FONT;

	return pScheme->GetFont( pszFontName, true );
}

//=============================================================================
// CSixesClassModel
//=============================================================================

//-----------------------------------------------------------------------------
// Purpose: Builds the model panel KV by hand (same shape as the retail
//          classes_*.res "model" blocks), applies it, then loads the model.
//-----------------------------------------------------------------------------
CSixesClassModel::CSixesClassModel( vgui::Panel *parent, const char *pszName,
									const char *pszModelPath, const char *pszIdleSequence,
									int iClassGroup ) :
	BaseClass( parent, pszName ),
	m_iClassGroup( iClassGroup )
{
	// Auto-frame the model so it fills the panel (CBaseModelPanel::PerformLayout
	// calls LookAtBounds when this is set).
	m_bStartFramed = true;

	// CMDLPanel::ApplySchemeSettings applies a "MenuBorder" border and syncs the
	// render clear color with the panel bg color. We paint the card chrome in
	// CSixesRoleCard::Paint, so kill the border and match the clear color to the
	// card background to blend the model into it.
	SetPaintBorderEnabled( false );
	SetBgColor( kCardBg );

	KeyValues *pKV = new KeyValues( "sixes_class_model" );
	pKV->SetFloat( "fov", 25.0f );
	pKV->SetBool( "render_texture", true );
	// m_bStartFramed is a CPanelAnimationVar: Panel::ApplySettings first resets
	// it to its default ("0") and only then reads keys from the KV, so the flag
	// has to come from the KV itself (a plain assignment in the ctor is clobbered).
	pKV->SetBool( "start_framed", true );

	KeyValues *pModel = pKV->FindKey( "model", true );
	pModel->SetString( "modelname", pszModelPath );
	// TF2 player models face +X; yaw 180 turns them toward the framing camera
	// (same trick as resource/ui/teammenu.res).
	pModel->SetFloat( "angles_x", 0.0f );
	pModel->SetFloat( "angles_y", 180.0f );
	pModel->SetFloat( "angles_z", 0.0f );

	KeyValues *pAnim = pModel->FindKey( "animation", true );
	pAnim->SetString( "name", "idle" );
	pAnim->SetString( "sequence", pszIdleSequence );
	pAnim->SetBool( "default", true );

	// ApplySettings parses the KV (framing offsets, FOV, default anim) and
	// disables mouse input on the model so hover events reach the card.
	ApplySettings( pKV );
	pKV->deleteThis();

	// Load the model; SetupModelDefaults inside picks up the default idle anim.
	SetMDL( pszModelPath );

	m_bDebugPainted = false;
	Warning( "Sixes: %s SetMDL('%s') studioHdr=%p framed=%d\n",
		GetName(), pszModelPath, ( void * ) GetStudioHdr(), m_bStartFramed );
}

//-----------------------------------------------------------------------------
// Purpose: Debug one-shot: confirms CPotteryWheelPanel::Paint -> OnPaint3D
//          actually reaches us (i.e. the panel is painted and sized).
//-----------------------------------------------------------------------------
void CSixesClassModel::PostPaint3D( IMatRenderContext *pRenderContext )
{
	if ( !m_bDebugPainted )
	{
		m_bDebugPainted = true;
		int wide, tall;
		GetSize( wide, tall );
		Warning( "Sixes: %s PostPaint3D ran, size=%dx%d studioHdr=%p\n",
			GetName(), wide, tall, ( void * ) GetStudioHdr() );
	}

	BaseClass::PostPaint3D( pRenderContext );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CSixesClassModel::~CSixesClassModel()
{
}

//-----------------------------------------------------------------------------
// Purpose: Tuning aid. Optional file sixes/taunts.txt in the mod directory
//          with lines "<scout|soldier|demo|medic> <value>" where <value> is
//          either an index 1..9 (taunt0N) or a raw sequence name. When
//          present it overrides the per-class cvars so taunts can be swept
//          in-game without a rebuild. Writes "" when there is no entry.
//-----------------------------------------------------------------------------
static void ReadTauntOverride( int iGroup, char *pszOut, int nOutSize )
{
	static const char *s_pGroupNames[ 4 ] = { "scout", "soldier", "demo", "medic" };

	pszOut[ 0 ] = '\0';

	FileHandle_t fh = filesystem->Open( "sixes/taunts.txt", "r" );
	if ( !fh )
		return;

	char szBuf[ 4096 ];
	int nRead = filesystem->Read( szBuf, sizeof( szBuf ) - 1, fh );
	filesystem->Close( fh );

	szBuf[ nRead < ( int )sizeof( szBuf ) - 1 ? nRead : ( int )sizeof( szBuf ) - 1 ] = '\0';

	char *pLine = szBuf;
	while ( *pLine )
	{
		char *pNext = strpbrk( pLine, "\r\n" );
		if ( pNext )
		{
			*pNext = '\0';
			pNext++;
		}
		else
		{
			pNext = pLine + strlen( pLine );
		}

		char szName[ 32 ] = "";
		char szValue[ 64 ] = "";
		if ( sscanf( pLine, "%31s %63s", szName, szValue ) == 2 &&
			!stricmp( szName, s_pGroupNames[ iGroup ] ) )
		{
			Q_strncpy( pszOut, szValue, nOutSize );
		}

		if ( !*pNext )
			break;

		pLine = pNext;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Play the class taunt once. CBaseModelPanel::OnTick auto-reverts to
//          the default idle sequence when the taunt duration expires.
//-----------------------------------------------------------------------------
void CSixesClassModel::PlayTaunt( void )
{
	// Guard: model may have failed to load.
	if ( !GetStudioHdr() )
		return;

	// Tunable per class (some taunts carry heavy root motion, e.g. demo
	// "taunt01" drops to the ground). Value is either an index 1..9 (plays
	// "taunt0N") or a raw sequence name from the class model. The optional
	// sixes/taunts.txt override wins over the cvar while tuning.
	char szValue[ 64 ] = "";
	ReadTauntOverride( m_iClassGroup, szValue, sizeof( szValue ) );
	if ( !szValue[ 0 ] )
		Q_strncpy( szValue, s_pTauntCvars[ m_iClassGroup ]->GetString(), sizeof( szValue ) );

	char szSeqName[ 64 ];
	int iIdx = atoi( szValue );
	if ( iIdx >= 1 && iIdx <= 9 && szValue[ strspn( szValue, "0123456789" ) ] == '\0' )
	{
		Q_snprintf( szSeqName, sizeof( szSeqName ), "taunt%02d", iIdx );
	}
	else
	{
		Q_strncpy( szSeqName, szValue, sizeof( szSeqName ) );
	}

	PlaySequence( szSeqName );
}

//-----------------------------------------------------------------------------
// Purpose: Force the model back to its default idle animation (cursor exit
//          mid-taunt).
//-----------------------------------------------------------------------------
void CSixesClassModel::ResetToIdle( void )
{
	m_nActiveSequence = ACT_INVALID;
	m_flActiveSequenceDuration = 0.f;

	SetupModelDefaults();

	// Snap the framing back to the idle pose (camera may still be tracking
	// the last taunt frame).
	InvalidateLayout();
}

//-----------------------------------------------------------------------------
// Purpose: The camera stays fixed (framed on the idle pose) while a taunt
//          plays - re-framing every frame made the model jump around the
//          card. We only re-frame once the taunt expires and the model snaps
//          back to idle.
//-----------------------------------------------------------------------------
void CSixesClassModel::OnTick( void )
{
	bool bHadActive = ( m_nActiveSequence != ACT_INVALID );

	BaseClass::OnTick();

	bool bHasActive = ( m_nActiveSequence != ACT_INVALID );

	if ( bHadActive && !bHasActive )
	{
		InvalidateLayout();
	}
}

//=============================================================================
// CSixesRoleCard
//=============================================================================

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CSixesRoleCard::CSixesRoleCard( vgui::Panel *parent, const char *pszName,
								CSixesMatchDialog *pDialog, int iRole ) :
	BaseClass( parent, pszName ),
	m_pDialog( pDialog ),
	m_iRole( iRole ),
	m_bSelected( false ),
	m_bHovered( false ),
	m_pModel( NULL ),
	m_pRoleLabel( NULL )
{
	// We own mouse input. The inner model panel gets mouse input disabled by
	// CBaseModelPanel::ApplySettings, so IsWithinTraverse skips it and hover /
	// click events land on us.
	SetMouseInputEnabled( true );
	SetPaintBackgroundEnabled( false );
	SetPaintBorderEnabled( false );

	// Class group for taunt selection: 0/1 scout, 2/3 soldier, 4 demo, 5 medic.
	int iClassGroup = ( iRole <= 1 ) ? 0 : ( ( iRole <= 3 ) ? 1 : ( ( iRole == 4 ) ? 2 : 3 ) );

	m_pModel = new CSixesClassModel( this, "SixesClassModel",
									 s_RoleModelPaths[iRole], s_RoleIdleSequences[iRole],
									 iClassGroup );

	m_pRoleLabel = new CExLabel( this, "SixesRoleLabel",
								 pDialog->GetRoleLabel( iRole ) );
	m_pRoleLabel->SetFont( GetSchemeFont( m_pRoleLabel, "HudFontSmallBold" ) );
	m_pRoleLabel->SetColorStr( kLabelColor );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CSixesRoleCard::~CSixesRoleCard()
{
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CSixesRoleCard::PerformLayout( void )
{
	BaseClass::PerformLayout();

	int wide, tall;
	GetSize( wide, tall );

	// Model fills the card above the role-name strip.
	m_pModel->SetPos( 0, 0 );
	m_pModel->SetSize( wide, tall - kCardLabelTall );

	// Role name centered in the bottom strip.
	m_pRoleLabel->SizeToContents();
	m_pRoleLabel->SetPos( ( wide - m_pRoleLabel->GetWide() ) / 2,
						  tall - kCardLabelTall + ( kCardLabelTall - m_pRoleLabel->GetTall() ) / 2 );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CSixesRoleCard::Paint( void )
{
	int wide, tall;
	GetSize( wide, tall );

	// Card background (brighter when selected).
	vgui::surface()->DrawSetColor( m_bSelected ? kCardBgSelected : kCardBg );
	vgui::surface()->DrawFilledRect( 0, 0, wide, tall );

	// Dark strip behind the role name.
	int labelY = tall - kCardLabelTall;
	vgui::surface()->DrawSetColor( 0, 0, 0, 140 );
	vgui::surface()->DrawFilledRect( 1, labelY, wide - 1, tall - 1 );

	// Border (orange when selected).
	vgui::surface()->DrawSetColor( m_bSelected ? kCardBorderSelected : kCardBorder );
	vgui::surface()->DrawOutlinedRect( 0, 0, wide - 1, tall - 1 );

	BaseClass::Paint();
}

//-----------------------------------------------------------------------------
// Purpose: Hover starts the taunt.
//-----------------------------------------------------------------------------
void CSixesRoleCard::OnCursorEntered( void )
{
	m_bHovered = true;

	if ( m_pModel )
		m_pModel->PlayTaunt();

	BaseClass::OnCursorEntered();
}

//-----------------------------------------------------------------------------
// Purpose: Cursor exit cancels a running taunt and snaps back to idle.
//-----------------------------------------------------------------------------
void CSixesRoleCard::OnCursorExited( void )
{
	m_bHovered = false;

	if ( m_pModel )
		m_pModel->ResetToIdle();

	BaseClass::OnCursorExited();
}

//-----------------------------------------------------------------------------
// Purpose: Left click toggles selection and gives click feedback.
//-----------------------------------------------------------------------------
void CSixesRoleCard::OnMouseReleased( vgui::MouseCode code )
{
	if ( code == MOUSE_LEFT )
	{
		SetSelected( !m_bSelected );

		if ( m_pModel )
			m_pModel->PlayTaunt();

		if ( m_pDialog )
			m_pDialog->OnRoleCardClicked( m_iRole );
	}

	BaseClass::OnMouseReleased( code );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CSixesRoleCard::SetSelected( bool bSelected )
{
	if ( m_bSelected == bSelected )
		return;

	m_bSelected = bSelected;

	if ( m_pRoleLabel )
		m_pRoleLabel->SetColorStr( bSelected ? kLabelColorSelected : kLabelColor );

	Repaint();
}

//=============================================================================
// CSixesMatchDialog
//=============================================================================

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CSixesMatchDialog::CSixesMatchDialog( vgui::Panel *parent ) :
	BaseClass( parent, "SixesMatchDialog" ),
	m_bInQueue( false )
{
	m_pTitleLabel = NULL;
	m_pOnlineLabel = NULL;
	m_pStatusLabel = NULL;
	m_pFindButton = NULL;
	m_pCloseButton = NULL;
	for ( int i = 0; i < SIXES_ROLE_COUNT; ++i )
	{
		m_pRoleCards[i] = NULL;
		m_bRoleSelected[i] = false;
	}

	// Enable mouse input BEFORE creating children so the cards inherit it.
	SetMouseInputEnabled( true );

	CreateControls();

	SetKeyBoardInputEnabled( true );

	// Paint our own chrome; skip the default background/border passes.
	SetPaintBackgroundEnabled( false );
	SetPaintBorderEnabled( false );

	// MainMenuOverride.res puts FriendsContainer at zpos 5 (and CompetitiveAccessInfoPanel
	// at 1000); the engine paints siblings ordered by zpos, so a code-created panel with
	// the default zpos 0 would be painted UNDER the friends panel. 9999 keeps us above
	// everything in the main menu except TooltipPanel (10000), which should stay on top.
	SetZPos( 9999 );

	SetSize( 700, 640 );
	if ( parent )
	{
		SetPos( parent->GetWide() / 2 - 350, parent->GetTall() / 2 - 320 );
	}

	// Code-built panels don't get scheme settings automatically; force a scheme
	// reload + immediate layout so fonts/borders/colors resolve.
	InvalidateLayout( true, true );

	// Populate the online counter / status lines right away.
	UpdateStatus();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CSixesMatchDialog::~CSixesMatchDialog()
{
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
const char *CSixesMatchDialog::GetRoleLabel( int iRole )
{
	if ( iRole < 0 || iRole >= SIXES_ROLE_COUNT )
	{
		return "";
	}
	return s_RoleLabels[iRole];
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool CSixesMatchDialog::IsRoleSelected( int iRole ) const
{
	if ( iRole < 0 || iRole >= SIXES_ROLE_COUNT || !m_pRoleCards[iRole] )
	{
		return false;
	}
	return m_pRoleCards[iRole]->IsSelected();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CSixesMatchDialog::OnRoleCardClicked( int iRole )
{
	if ( iRole < 0 || iRole >= SIXES_ROLE_COUNT || !m_pRoleCards[iRole] )
		return;

	m_bRoleSelected[iRole] = m_pRoleCards[iRole]->IsSelected();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CSixesMatchDialog::CreateControls()
{
	m_pTitleLabel = new CExLabel( this, "SixesTitle", "SIXES - 6v6 MATCHMAKING" );
	m_pTitleLabel->SetFont( GetSchemeFont( m_pTitleLabel, "MenuMainTitle" ) );
	m_pTitleLabel->SetColorStr( kTitleColor );

	m_pOnlineLabel = new CExLabel( this, "SixesOnlineLabel", "" );
	m_pOnlineLabel->SetFont( GetSchemeFont( m_pOnlineLabel, "HudFontSmall" ) );
	m_pOnlineLabel->SetColorStr( kDimColor );

	// Two rows of three cards. Top: Flank Scout, Pocket Scout, Demoman.
	// Bottom: Roamer Soldier, Pocket Soldier, Medic.
	for ( int col = 0; col < 3; ++col )
	{
		int iRole = s_iGridTopRow[col];
		m_pRoleCards[iRole] = new CSixesRoleCard( this, s_RolePanelNames[iRole], this, iRole );
	}
	for ( int col = 0; col < 3; ++col )
	{
		int iRole = s_iGridBottomRow[col];
		m_pRoleCards[iRole] = new CSixesRoleCard( this, s_RolePanelNames[iRole], this, iRole );
	}

	m_pStatusLabel = new CExLabel( this, "SixesStatusLabel", "" );
	m_pStatusLabel->SetFont( GetSchemeFont( m_pStatusLabel, "HudFontSmall" ) );
	m_pStatusLabel->SetColorStr( kDimColor );

	m_pFindButton = new CExButton( this, "SixesFindButton", "SZUKAJ MECZU", this, "sixes_queue_start" );
	m_pCloseButton = new CExButton( this, "SixesCloseButton", "Zamknij", this, "sixes_close" );

	m_pFindButton->SetFontStr( "HudFontSmall" );
	m_pFindButton->SetColorStr( "White" );
	m_pFindButton->SetMouseInputEnabled( true );

	m_pCloseButton->SetFontStr( "HudFontSmall" );
	m_pCloseButton->SetColorStr( "White" );
	m_pCloseButton->SetMouseInputEnabled( true );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CSixesMatchDialog::PerformLayout( void )
{
	BaseClass::PerformLayout();

	int wide, tall;
	GetSize( wide, tall );

	const int pad = 20;
	const int gap = 20;

	m_pTitleLabel->SizeToContents();
	m_pTitleLabel->SetPos( pad, 14 );

	int y = 14 + m_pTitleLabel->GetTall() + 6;

	m_pOnlineLabel->SizeToContents();
	m_pOnlineLabel->SetPos( pad, y );
	y += m_pOnlineLabel->GetTall() + 14;

	// Top row.
	for ( int col = 0; col < 3; ++col )
	{
		int iRole = s_iGridTopRow[col];
		m_pRoleCards[iRole]->SetPos( pad + col * ( kCardWide + gap ), y );
		m_pRoleCards[iRole]->SetSize( kCardWide, kCardTall );
	}
	y += kCardTall + 14;

	// Bottom row.
	for ( int col = 0; col < 3; ++col )
	{
		int iRole = s_iGridBottomRow[col];
		m_pRoleCards[iRole]->SetPos( pad + col * ( kCardWide + gap ), y );
		m_pRoleCards[iRole]->SetSize( kCardWide, kCardTall );
	}
	y += kCardTall + 8;

	m_pStatusLabel->SizeToContents();
	m_pStatusLabel->SetPos( pad, y );

	// Buttons pinned to the bottom.
	int btnY = tall - 40 - 16;
	m_pFindButton->SetPos( pad, btnY );
	m_pFindButton->SetSize( 300, 40 );

	m_pCloseButton->SetPos( wide - pad - 140, btnY );
	m_pCloseButton->SetSize( 140, 40 );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CSixesMatchDialog::Paint( void )
{
	int wide, tall;
	GetSize( wide, tall );

	// Dark warm background, TF2-style.
	vgui::surface()->DrawSetColor( kDialogBg );
	vgui::surface()->DrawFilledRect( 0, 0, wide, tall );

	// Border.
	vgui::surface()->DrawSetColor( kDialogBorder );
	vgui::surface()->DrawOutlinedRect( 0, 0, wide - 1, tall - 1 );

	BaseClass::Paint();
}

//-----------------------------------------------------------------------------
// Purpose: Refresh the online counter / queue status lines.
//-----------------------------------------------------------------------------
void CSixesMatchDialog::UpdateStatus()
{
	char buf[512];

	const char *pszBackend = sixes_backend_url.GetString();
	if ( !pszBackend || !pszBackend[0] )
	{
		Q_snprintf( buf, sizeof( buf ),
			"Wybierz role i kliknij SZUKAJ MECZU. (backend nie skonfigurowany - ustaw sixes_backend_url)" );
	}
	else
	{
		Q_snprintf( buf, sizeof( buf ), "Wybierz role i kliknij SZUKAJ MECZU. backend: %s", pszBackend );
	}
	m_pStatusLabel->SetText( buf );

	// Online counter comes from the backend; stub value until it's wired up.
	m_pOnlineLabel->SetText( "Graczy online: ... (backend niepodlaczony)" );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CSixesMatchDialog::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "sixes_queue_start" ) )
	{
		bool bAnyRole = false;
		for ( int i = 0; i < SIXES_ROLE_COUNT; ++i )
		{
			if ( IsRoleSelected( i ) )
			{
				bAnyRole = true;
				break;
			}
		}

		if ( !bAnyRole )
		{
			m_pStatusLabel->SetText( "Wybierz przynajmniej jedna role." );
			return;
		}

		m_bInQueue = true;
		UpdateStatus();
		return;
	}
	else if ( !Q_stricmp( command, "sixes_close" ) )
	{
		m_bInQueue = false;
		SetVisible( false );
		return;
	}

	BaseClass::OnCommand( command );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CSixesMatchDialog::OnKeyCodeTyped( vgui::KeyCode code )
{
	if ( code == KEY_ESCAPE )
	{
		m_bInQueue = false;
		SetVisible( false );
		return;
	}

	BaseClass::OnKeyCodeTyped( code );
}