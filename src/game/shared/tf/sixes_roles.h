//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose:	Sixes role definitions - static data + lookup helpers only.
//			Role slot bookkeeping lives in CTFGameRules (server-side, see
//			tf_gamerules.cpp). Header-only on purpose: no project file entries needed.
//
//=============================================================================

#ifndef SIXES_ROLES_H
#define SIXES_ROLES_H

#include "tf_shareddefs.h"	// ETFClass (TF_CLASS_*), TF_TEAM_* helpers

enum SixesRole
{
	SIXES_ROLE_INVALID = -1,

	SIXES_ROLE_FLANK_SCOUT = 0,		// Scout - fast flank pressure
	SIXES_ROLE_POCKET_SCOUT,		// Scout - pocket / secondary burst
	SIXES_ROLE_COMBO_SCOUT = SIXES_ROLE_POCKET_SCOUT, // Legacy enum alias
	SIXES_ROLE_POCKET_SOLDIER,		// Soldier - bodyguards the medic, anchors teamfights
	SIXES_ROLE_ROAMER,				// Soldier - roams, punishes overextensions
	SIXES_ROLE_DEMOMAN,
	SIXES_ROLE_MEDIC,

	SIXES_ROLE_COUNT
};

struct SixesRoleDef
{
	const char *m_pszId;
	const char *m_pszDisplayName;
	int m_iClassIndex;	// TF_CLASS_*
};

// Sentinel for the server-side role slot table: no player holds this slot.
enum { SIXES_ROLE_SLOT_EMPTY = -1 };

// Internal linkage: a private copy per translation unit is harmless (header-only data).
static const SixesRoleDef g_aSixesRoles[ SIXES_ROLE_COUNT ] =
{
	{ "flank_scout",    "Flank Scout",    TF_CLASS_SCOUT },
	{ "pocket_scout",   "Pocket Scout",   TF_CLASS_SCOUT },
	{ "pocket_soldier", "Pocket Soldier", TF_CLASS_SOLDIER },
	{ "roamer",         "Roamer",         TF_CLASS_SOLDIER },
	{ "demoman",        "Demoman",        TF_CLASS_DEMOMAN },
	{ "medic",          "Medic",          TF_CLASS_MEDIC },
};

inline bool SixesRoles_IsValidRole( int iRole )
{
	return iRole >= 0 && iRole < SIXES_ROLE_COUNT;
}

inline int SixesRoles_FindRoleById( const char *pRoleId )
{
	if ( !pRoleId || !*pRoleId )
		return SIXES_ROLE_INVALID;

	// Keep the pre-rename command identifier working for existing configs.
	if ( FStrEq( pRoleId, "combo_scout" ) )
		return SIXES_ROLE_POCKET_SCOUT;

	for ( int i = 0; i < SIXES_ROLE_COUNT; i++ )
	{
		if ( FStrEq( pRoleId, g_aSixesRoles[ i ].m_pszId ) )
			return i;
	}

	return SIXES_ROLE_INVALID;
}

inline int SixesRoles_ClassForRole( int iRole )
{
	return SixesRoles_IsValidRole( iRole ) ? g_aSixesRoles[ iRole ].m_iClassIndex : TF_CLASS_UNDEFINED;
}

inline const char *SixesRoles_DisplayName( int iRole )
{
	return SixesRoles_IsValidRole( iRole ) ? g_aSixesRoles[ iRole ].m_pszDisplayName : "";
}

#endif // SIXES_ROLES_H