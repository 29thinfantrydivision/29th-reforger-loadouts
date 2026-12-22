//------------------------------------------------------------------------------------------------
//! What the loadout menu says: names, tips and the reasons a row is greyed out. No widgets.
//------------------------------------------------------------------------------------------------
class RK29_MenuWords
{
	//! An exclusion's note spells out a list of at most this many.
	protected static const int NAMED_IN_NOTE = 3;

	//------------------------------------------------------------------------------------------------
	//! The answer to a group, null being None.
	static string NameOf(RK29_ResolvedEntry e)
	{
		if (!e)
			return "None";
		return e.Label();
	}

	//------------------------------------------------------------------------------------------------
	//! A gun's tile says what the gun itself is called, whatever its row was given to say.
	static string GunNameOf(RK29_ResolvedEntry e)
	{
		string itemName;
		if (e && e.m_sPrefab != ResourceName.Empty)
			itemName = RK29_ItemNames.Get(e.m_sPrefab);
		if (itemName != "")
			return itemName;
		return NameOf(e);
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName PictureOf(RK29_ResolvedEntry e)
	{
		if (!e)
			return ResourceName.Empty;
		return e.Picture();
	}

	//------------------------------------------------------------------------------------------------
	//! The body slot a gun is dressed in, numbered as RK29_WeaponClaims numbers them.
	static string SlotCaptionOf(int slot)
	{
		switch (slot)
		{
			case 0:	return "PRIMARY";
			case 1:	return "SECONDARY";
			case 2:	return "SIDEARM";
		}
		return "WEAPON";
	}

	//------------------------------------------------------------------------------------------------
	//! Why a part of a garment cannot be taken: the garment worn has no slot for it. Names the section
	//! to change and never one garment, so it stays true as garments are added.
	static string HostNeedOf(notnull array<ref RK29_ResolvedGroup> offer, notnull RK29_ResolvedGroup g)
	{
		return "Needs a compatible " + HostLabelOf(offer, g);
	}

	//------------------------------------------------------------------------------------------------
	//! The same, said in the garment's own panel.
	static string HostIncompatibleOf(notnull array<ref RK29_ResolvedGroup> offer, notnull RK29_ResolvedGroup g)
	{
		return "Not compatible with current " + HostLabelOf(offer, g);
	}

	//------------------------------------------------------------------------------------------------
	//! The slot's own name where the garment is no choice of the kit's.
	protected static string HostLabelOf(notnull array<ref RK29_ResolvedGroup> offer, notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedEntry refused = g.RefusedEntry();
		if (refused && refused.m_sBlockedGroup != "")
		{
			RK29_ResolvedGroup host = RK29_KitOffer.FindGroup(offer, refused.m_sBlockedGroup);
			if (host && host.Label() != "")
				return host.Label();
		}
		return g.m_sGarmentSlot;
	}

	//------------------------------------------------------------------------------------------------
	static string MinusTipOf(notnull RK29_ResolvedEntry e)
	{
		return "Min: " + e.Floor().ToString();
	}

	//------------------------------------------------------------------------------------------------
	static string PlusTipOf(notnull RK29_ResolvedEntry e)
	{
		return "Max: " + e.Ceiling().ToString();
	}

	//------------------------------------------------------------------------------------------------
	//! The hover tip draws the supplies icon after this.
	static string CostTipOf(notnull RK29_ResolvedEntry e)
	{
		return "Cost: " + e.m_iCost.ToString();
	}

	//------------------------------------------------------------------------------------------------
	//! What a dress could not place, folded to one line per item - "2x Bandage" - in drop order.
	//! Shared by the weight row's tip and the refusal under the Apply button, so the two cannot come
	//! to different readings of the same overflow.
	static void DroppedLines(array<ResourceName> dropped, notnull array<string> outLines)
	{
		outLines.Clear();
		if (!dropped)
			return;

		array<string> order = {};
		map<string, int> counts = new map<string, int>();
		foreach (ResourceName prefab : dropped)
		{
			string label = RK29_ItemNames.Get(prefab);
			if (!counts.Contains(label))
				order.Insert(label);
			counts.Set(label, counts.Get(label) + 1);
		}

		foreach (string label : order)
			outLines.Insert(string.Format("%1x %2", counts.Get(label), label));
	}

	//------------------------------------------------------------------------------------------------
	//! "" for a row with no problem to report - AttachHoverTip takes an empty string as "attach
	//! nothing", so a healthy preset answers the cursor with silence. changedSections is
	//! ChangedSectionsOf's answer. An outdated kit's tip is authored line by line and attached with
	//! keepLines, so every fixed line here stays inside RK29_HoverTip.TIP_CHARS_PER_LINE by hand.
	static string PresetTipOf(bool loadable, string changedSections)
	{
		if (!loadable)
			return "Saved by an older build in a picks format this one cannot read. It can only be"
				+ " deleted.";

		if (changedSections == "")
			return "";

		return "Changed since you saved this:\n" + changedSections
			+ "\n\nLoad it to see the kit as it is\nnow; save again to clear this.";
	}

	//------------------------------------------------------------------------------------------------
	//! One line per changed SECTION, not per item - a removed entry has no name left to give. Labels
	//! are deduplicated; groups the offer no longer has fold into one count line.
	static string ChangedSectionsOf(notnull array<ref RK29_ResolvedGroup> changed, int gone,
		RK29_KitSetup setup)
	{
		array<string> lines = {};
		foreach (RK29_ResolvedGroup g : changed)
		{
			string label = SectionLabelOf(g, setup);
			if (!lines.Contains(label))
				lines.Insert(label);
		}

		if (gone == 1)
			lines.Insert("1 option no longer in this kit");
		else if (gone > 1)
			lines.Insert(gone.ToString() + " options no longer in this kit");

		return SCR_StringHelper.Join("\n", lines);
	}

	//------------------------------------------------------------------------------------------------
	//! The group's own caption, with the owning gun's name in front for weapon-owned groups:
	//! "Magazines" and "Optic" repeat across every gun a kit can carry.
	protected static string SectionLabelOf(notnull RK29_ResolvedGroup g, RK29_KitSetup setup)
	{
		string label = g.Label();

		// "Equipment" alone does not say which emplacement changed
		if (g.m_sOwnerGearSet != "")
			return g.m_sOwnerGearSetLabel + " " + label;

		if (g.m_sOwnerWeapon == "" || !setup)
			return label;

		string gun = RK29_ItemNames.Get(setup.WeaponPrefab(g.m_sOwnerWeapon));
		if (gun == "")
			return label;

		return gun + " " + label;
	}

	//------------------------------------------------------------------------------------------------
	static string ExclusionNoteOf(notnull array<ref RK29_ResolvedGroup> offer,
		notnull array<ref RK29_Exclusion> excludes)
	{
		array<string> notes = {};
		foreach (RK29_Exclusion exclusion : excludes)
		{
			array<RK29_ResolvedGroup> targets = {};
			RK29_ExclusionBlocks.CollectExclusionTargets(exclusion, offer, targets);
			array<string> effects = {};
			foreach (RK29_ResolvedGroup target : targets)
			{
				string effect = EffectOn(offer, exclusion, target);
				if (effect != "")
					effects.Insert(effect);
			}
			if (effects.IsEmpty())
				continue;

			string note = SCR_StringHelper.Join(" ", effects);
			if (exclusion.m_iMoreThan > 0)
			{
				string weaponId, groupId, entryId;
				RK29_OfferPath.SplitTarget(exclusion.m_sWhen, weaponId, groupId, entryId);
				string counted = exclusion.m_iMoreThan.ToString();
				RK29_ResolvedGroup source = RK29_OfferPath.FindGroupOwnedBy(offer, weaponId, groupId);
				if (source && entryId == "")
					counted += " from " + source.Label();
				note = "Taking more than " + counted + ": " + note;
			}
			notes.Insert(note);
		}
		return SCR_StringHelper.Join("\n", notes);
	}

	//------------------------------------------------------------------------------------------------
	//! What the exclusion does to one section, by what goes or by what stays, whichever is the
	//! shorter list. Empty where it changes nothing on this side.
	protected static string EffectOn(notnull array<ref RK29_ResolvedGroup> offer,
		notnull RK29_Exclusion exclusion, notnull RK29_ResolvedGroup target)
	{
		array<string> gone = {};
		array<string> left = {};
		foreach (RK29_ResolvedEntry e : target.m_aEntries)
		{
			if (!e)
				continue;
			array<string> list = left;
			if (RK29_ExclusionBlocks.IsRuledOut(exclusion, offer, target, e))
				list = gone;
			string label = e.Label();
			if (!list.Contains(label))
				list.Insert(label);
		}

		string section = target.Label();
		bool noneGoes = target.m_bAllowEmpty
			&& RK29_ExclusionBlocks.IsRuledOut(exclusion, offer, target, null);
		if (gone.IsEmpty())
		{
			if (noneGoes)
				return section + " cannot be None.";
			return "";
		}
		if (left.IsEmpty())
			return "Blocks " + section + ".";

		if (gone.Count() <= NAMED_IN_NOTE && gone.Count() <= left.Count())
		{
			string blocks = "Blocks " + SCR_StringHelper.Join(", ", gone) + ".";
			if (noneGoes)
				blocks += " " + section + " cannot be None.";
			return blocks;
		}

		if (target.m_bAllowEmpty && !noneGoes)
			left.Insert("None");
		if (left.Count() <= NAMED_IN_NOTE)
			return "Limits " + section + " to " + SCR_StringHelper.Join(", ", left) + ".";
		return "Blocks some of " + section + ".";
	}

	//------------------------------------------------------------------------------------------------
	//! Why a row is greyed out, in terms of a row the player can go and change.
	static string BlockedTipOf(notnull array<ref RK29_ResolvedGroup> offer, notnull RK29_ResolvedGroup g,
		notnull RK29_ResolvedEntry e)
	{
		string what;
		if (e.m_sBlockedGroup != "")
		{
			RK29_ResolvedGroup src = RK29_KitOffer.FindGroup(offer, e.m_sBlockedGroup);
			if (src)
			{
				RK29_ResolvedEntry culprit = src.FindEntry(e.m_sBlockedEntry);
				if (culprit)
					what = culprit.Label() + " (" + src.m_sDisplayName + ")";
			}
		}

		// first: the row that refused it is the garment worn, and "Needs <that garment>" would be backwards
		if (g.IsGarmentAttachmentGroup() && e.m_bBlockedMissing)
			return HostNeedOf(offer, g);

		if (g.IsClothingGroup() && !e.m_bByRule && e.m_sBlockedGroup != "")
		{
			if (e.m_sBlockedEntry == "")
				return "Leaves no room for " + LabelIn(offer, e.m_sBlockedGroup) + ", which this kit must wear.";
			if (what != "")
				return "Cannot be worn with " + what + ".";
		}

		if (e.m_bByRule)
		{
			string section = LabelIn(offer, e.m_sBlockedGroup);
			if (section == "")
				return "Ruled out by another choice.";
			if (e.m_sBlockedEntry == RK29_EntryNone.ID)
				return "Cannot be taken while " + section + " is None.";
			if (e.m_iBlockedMoreThan > 0 && what == "")
				return string.Format("Cannot be taken with more than %1 from %2.", e.m_iBlockedMoreThan, section);
			if (e.m_iBlockedMoreThan > 0)
				return string.Format("Cannot be taken with more than %1x %2.", e.m_iBlockedMoreThan, what);
			if (what == "")
				what = section;
			return "Cannot be taken with " + what + ".";
		}

		if (e.m_bBlockedMissing)
		{
			if (what != "")
				return "Needs " + what + ".";
			return "Needs something this weapon is not carrying.";
		}

		if (what != "")
			return "Cannot be fitted alongside " + what + ".";
		return "The weapon itself leaves no room for this.";
	}

	//------------------------------------------------------------------------------------------------
	protected static string LabelIn(notnull array<ref RK29_ResolvedGroup> offer, string groupId)
	{
		RK29_ResolvedGroup g = RK29_KitOffer.FindGroup(offer, groupId);
		if (!g)
			return "";
		return g.Label();
	}
}
