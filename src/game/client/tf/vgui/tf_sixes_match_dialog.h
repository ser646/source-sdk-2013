//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Sixes 6v6 matchmaking dialog: class cards with 3D models, role
//          selection and queue status. Opened from the main menu "Sixes" button.
//
//=============================================================================//

#ifndef TF_SIXES_MATCH_DIALOG_H
#define TF_SIXES_MATCH_DIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include "tf_controls.h"
#include "game_controls/basemodel_panel.h"

class CSixesMatchDialog;

//-----------------------------------------------------------------------------
// Purpose: One 3D class card. Renders a player model (auto-framed), plays a
//          taunt when hovered and reports clicks back to the dialog.
//
//          Inheritance (model rendering, no local-player dependency so it works
//          in the main menu):
//            vgui::Panel -> EditablePanel -> CPotteryWheelPanel -> CMDLPanel
//              -> CBaseModelPanel -> CSixesClassModel
//          The card itself is a plain Panel that owns mouse input (hover/click);
//          the inner model panel has mouse input disabled so events reach us.
//-----------------------------------------------------------------------------
class CSixesClassModel : public CBaseModelPanel
{
	DECLARE_CLASS_SIMPLE( CSixesClassModel, CBaseModelPanel );

public:
	CSixesClassModel( vgui::Panel *parent, const char *pszName,
					  const char *pszModelPath, const char *pszIdleSequence,
					  int iClassGroup );
	virtual ~CSixesClassModel();

	// Play the class taunt once (auto-reverts to the idle anim via OnTick).
	// The taunt comes from a per-class cvar (sixes_taunt_<class>): index
	// 1..9 ("taunt0N") or a raw sequence name from the class model.
	void PlayTaunt( void );

	// Re-frames the camera back to the idle pose once the taunt expires.
	virtual void	OnTick( void );

	// Force the model back to its default idle animation (used on cursor exit).
	void ResetToIdle( void );

	// Debug: one-shot log that the 3D paint path actually runs.
	virtual void	PostPaint3D( IMatRenderContext *pRenderContext );

private:
	int				m_iClassGroup;	// 0 scout, 1 soldier, 2 demo, 3 medic
	bool			m_bDebugPainted;
};

//-----------------------------------------------------------------------------
// Purpose: Clickable/hoverable role card container.
//-----------------------------------------------------------------------------
class CSixesRoleCard : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CSixesRoleCard, vgui::Panel );

public:
	CSixesRoleCard( vgui::Panel *parent, const char *pszName,
					CSixesMatchDialog *pDialog, int iRole );
	virtual ~CSixesRoleCard();

	virtual void	Paint( void );
	virtual void	PerformLayout( void );
	virtual void	OnCursorEntered( void );
	virtual void	OnCursorExited( void );
	virtual void	OnMouseReleased( vgui::MouseCode code );

	void			SetSelected( bool bSelected );
	bool			IsSelected( void ) const { return m_bSelected; }

private:
	CSixesMatchDialog	*m_pDialog;
	int					m_iRole;
	bool				m_bSelected;
	bool				m_bHovered;

	CSixesClassModel	*m_pModel;
	CExLabel			*m_pRoleLabel;
};

//-----------------------------------------------------------------------------
// Purpose: Overlay panel with the 6v6 class cards and the queue state.
//-----------------------------------------------------------------------------
class CSixesMatchDialog : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CSixesMatchDialog, vgui::EditablePanel );

public:
	CSixesMatchDialog( vgui::Panel *parent );
	virtual ~CSixesMatchDialog();

	virtual void	OnCommand( const char *command );
	virtual void	Paint( void );
	virtual void	PerformLayout( void );
	virtual void	OnKeyCodeTyped( vgui::KeyCode code );

	enum { SIXES_ROLE_COUNT = 6 };

	static const char *GetRoleLabel( int iRole );
	bool				IsRoleSelected( int iRole ) const;

	// Called by a CSixesRoleCard when it is clicked.
	void				OnRoleCardClicked( int iRole );

private:
	void				CreateControls();
	void				UpdateStatus();

	CSixesRoleCard		*m_pRoleCards[SIXES_ROLE_COUNT];
	CExLabel			*m_pTitleLabel;
	CExLabel			*m_pOnlineLabel;
	CExLabel			*m_pStatusLabel;
	CExButton			*m_pFindButton;
	CExButton			*m_pCloseButton;

	bool				m_bRoleSelected[SIXES_ROLE_COUNT];
	bool				m_bInQueue;
};

#endif // TF_SIXES_MATCH_DIALOG_H