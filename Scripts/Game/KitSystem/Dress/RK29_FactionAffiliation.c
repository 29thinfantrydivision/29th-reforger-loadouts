//------------------------------------------------------------------------------------------------
//! Scores a character's outfit again after a kit dressed it; vanilla does it once per life, before the kit is
//! on. InitPlayerOutfitFaction_S inserts its two handlers on every call, and only the destructor and
//! DisableUpdatingPerceivedFaction remove them, so take them off first.
//------------------------------------------------------------------------------------------------
modded class SCR_CharacterFactionAffiliationComponent
{
	//------------------------------------------------------------------------------------------------
	//! Server only. Not confirmed in play: the leak was found by reading vanilla.
	void RK29_RebuildOutfitFaction_S()
	{
		if (!HasPerceivedFaction())
		{
			InitPlayerOutfitFaction_S();
			return;
		}

		if (m_PerceivedManager)
			m_PerceivedManager.GetOnPerceivedFactionChangesAffectsAIChanged().Remove(OnPerceivedFactionChangesAffectsAIChanged);

		DisableUpdatingPerceivedFaction_S();
		InitPlayerOutfitFaction_S();
	}
}
