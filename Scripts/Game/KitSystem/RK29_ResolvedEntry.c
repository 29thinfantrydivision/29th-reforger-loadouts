//------------------------------------------------------------------------------------------------
//! Post-override view of one entry. m_Def is the catalog object and is never mutated - the
//! numbers overrides adjust live here as copies.
class RK29_ResolvedEntry
{
	string m_sId;
	bool m_bDefault;
	ref RK29_ChoiceEntryBase m_Def;
	int m_iMin;
	int m_iDefault;
	//! -1 = uncapped. Only ITEM entries copy a cap.
	int m_iMax = -1;
	int m_iCost = 1;

	//! The garment type or catalog list this entry came from; empty for the group's own. An exclusion
	//! naming that type or list reaches only these - RK29_KitResolve.TargetReaches.
	string m_sFromGroup;

	//! Set by EnforceAttachmentLegality: the entry stays in the offer and on screen, marked rather
	//! than removed. Stored as who, not as a sentence - the menu writes the wording. Empty
	//! m_sBlockedGroup means the weapon itself is the reason (a welded-on M203), so there is no
	//! row to point at.
	bool m_bBlocked;
	bool m_bBlockedMissing;   // true = it needs something absent; false = something present is in the way
	string m_sBlockedGroup;
	string m_sBlockedEntry;
	//! true = an exclusion or gear rule says so, false = the prefabs cannot go together.
	bool m_bByRule;
	int m_iBlockedMoreThan;   // how many of the culprit it takes, 0 = one is enough

	//! The exclusions taking this entry can fire, null when none. Filled whether or not one
	//! is firing - the player must see the consequence before the click, so it cannot be
	//! derived from what is already blocked.
	ref array<ref RK29_Exclusion> m_aExcludes;

	//------------------------------------------------------------------------------------------------
	void AddExclusion(notnull RK29_Exclusion exclusion)
	{
		if (!m_aExcludes)
			m_aExcludes = {};
		if (!m_aExcludes.Contains(exclusion))
			m_aExcludes.Insert(exclusion);
	}
}

//------------------------------------------------------------------------------------------------
class RK29_ContentsResult
{
	ref RK29_ResolvedGroup m_Group;
	ref array<string> m_aNotFound = {};
	ref array<string> m_aFaults = {};
	int m_iAdded;
	bool m_bShed;
}
