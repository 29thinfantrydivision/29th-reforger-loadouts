//------------------------------------------------------------------------------------------------
//! Swaps a body's head for its painted twin.
//------------------------------------------------------------------------------------------------
class RK29_FacePaint
{
	//------------------------------------------------------------------------------------------------
	//! The kit decides the face on every apply: NONE washes any Headcamo head (what ACE Facepaint
	//! swaps to) back to the plain face, a pattern paints a face not already wearing it. Heads
	//! resolve by reverse lookup in the faction's visual identities, so no script names the optional
	//! mod. `preview` is the mannequins: a local body, quiet, no SetIdentity.
	static void Apply(notnull IEntity character, RK29_EFacePaint pattern, bool preview)
	{
		CharacterIdentityComponent identityComp = CharacterIdentityComponent.Cast(
			character.FindComponent(CharacterIdentityComponent));
		if (!identityComp || !identityComp.GetIdentity())
			return;

		VisualIdentity visual = identityComp.GetIdentity().GetVisualIdentity();
		SCR_CharacterFactionAffiliationComponent affiliation = SCR_CharacterFactionAffiliationComponent.Cast(
			character.FindComponent(SCR_CharacterFactionAffiliationComponent));
		if (!visual || !affiliation || !affiliation.GetAffiliatedFaction())
			return;

		FactionIdentity factionIdentity = affiliation.GetAffiliatedFaction().GetFactionIdentity();
		if (!factionIdentity)
			return;

		ResourceName head = visual.GetHead();
		string suffix = SuffixOf(pattern);
		array<ref VisualIdentity> candidates = {};
		factionIdentity.GetVisualIdentities(candidates);
		foreach (VisualIdentity candidate : candidates)
		{
			array<ResourceName> camos = {};
			CamoHeadsOf(candidate, camos);
			bool painted = camos.Contains(head);
			if (!painted && candidate.GetHead() != head)
				continue;

			if (suffix.IsEmpty())
			{
				if (painted)
					SetHead(identityComp, visual, candidate.GetHead(), preview);
				return;
			}

			foreach (ResourceName camo : camos)
			{
				if (!camo.EndsWith(suffix))
					continue;

				if (camo != head)
					SetHead(identityComp, visual, camo, preview);
				return;
			}

			if (!preview)
				Print(string.Format("[RK29] face paint: %1 has no %2 head",
					FilePath.StripPath(candidate.GetHead()),
					typename.EnumToString(RK29_EFacePaint, pattern)), LogLevel.WARNING);
			return;
		}

		if (!suffix.IsEmpty() && !preview)
			Print("[RK29] face paint: head is not in the faction's visual identities", LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	protected static string SuffixOf(RK29_EFacePaint pattern)
	{
		switch (pattern)
		{
			case RK29_EFacePaint.PATTERN_01:
				return "_01.et";
			case RK29_EFacePaint.PATTERN_02:
				return "_02.et";
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected static void SetHead(notnull CharacterIdentityComponent identityComp,
		notnull VisualIdentity visual, ResourceName head, bool preview)
	{
		visual.SetHead(head);
		identityComp.CommitChanges();
		if (preview)
			return;

		// SetIdentity is the documented replicating call; CommitChanges alone is not promised to
		// reach proxies mid-life. Same sequence as ACE Facepaint's own apply.
		identityComp.SetIdentity(identityComp.GetIdentity());
	}

	//------------------------------------------------------------------------------------------------
	//! GetHeadCamo past the end of the list answers the FIRST entry again, never empty - so the walk
	//! stops on a repeat, not on an empty answer alone.
	protected static void CamoHeadsOf(notnull VisualIdentity candidate, notnull array<ResourceName> outCamos)
	{
		for (int i = 0; i < 16; i++)
		{
			ResourceName camo = candidate.GetHeadCamo(i);
			if (camo.IsEmpty() || camo == candidate.GetHead() || outCamos.Contains(camo))
				return;

			outCamos.Insert(camo);
		}
	}
}
