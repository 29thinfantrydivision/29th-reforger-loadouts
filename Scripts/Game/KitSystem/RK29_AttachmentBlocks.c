//------------------------------------------------------------------------------------------------
//! Rules out attachments that need, or clash with, another one.
//------------------------------------------------------------------------------------------------
class RK29_AttachmentBlocks
{
	//------------------------------------------------------------------------------------------------
	//! What the weapon will actually carry once applied: the prefab's own fittings, minus whatever
	//! the kit's groups replace (a group replaces a fitting when their types share a seat), plus
	//! what those groups picked. skip is the group about to be judged, and leaving it out is not an
	//! optimisation: its own alternatives replace each other, so picking the suppressor would
	//! otherwise prune the flash hider that would have taken its place.
	static array<string> EffectiveMountedTypes(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string owner,
		ResourceName weapon, RK29_ResolvedGroup skip)
	{
		// a copy: MountedTypesOf hands back its cache entry, and this pass edits what it gets
		array<string> mounted = {};
		foreach (string t : RK29_KitCompose.MountedTypesOf(weapon))
			mounted.Insert(t);

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g == skip || !g.IsAttachmentGroup() || g.m_sOwnerWeapon != owner)
				continue;

			for (int i = mounted.Count() - 1; i >= 0; i--)
			{
				if (RK29_KitResolve.SharesSeatWithType(g, mounted[i]))
					mounted.RemoveOrdered(i);
			}

			RK29_ResolvedEntry chosen = RK29_GroupAnswer.PickedEntry(g, picks);
			if (!chosen)
				continue;
			RK29_EntryAttachment att = RK29_EntryAttachment.Cast(chosen.m_Def);
			if (!att)
				continue;
			RK29_AttachmentDef adef = setup.FindAttachmentDef(att.m_sAttachment);
			if (!adef || adef.m_sPrefab == ResourceName.Empty)
				continue;

			foreach (string t : RK29_KitCompose.AttachTypesOf(adef.m_sPrefab))
			{
				if (!mounted.Contains(t))
					mounted.Insert(t);
			}
		}
		return mounted;
	}

	//------------------------------------------------------------------------------------------------
	//! Entry id whose attachment declares `type`, or "". `only` narrows to a single entry (the
	//! group's current pick); null searches every entry.
	protected static string EntryOfferingType(notnull RK29_ResolvedGroup g,
		notnull RK29_KitSetup setup, string type, RK29_ResolvedEntry only)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e || (only && e != only))
				continue;
			RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e.m_Def);
			if (!att)
				continue;
			RK29_AttachmentDef adef = setup.FindAttachmentDef(att.m_sAttachment);
			if (!adef || adef.m_sPrefab == ResourceName.Empty)
				continue;
			if (!RK29_KitCompose.AttachTypesOf(adef.m_sPrefab).Contains(type))
				continue;

			return e.m_sId;
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Which of this weapon's groups put a type on the gun - the row an obstructed entry points the
	//! player at. Empty when the type came off the weapon prefab and no group speaks for it.
	protected static void FindPickedTypeSource(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string owner,
		string type, out string outGroup, out string outEntry)
	{
		outGroup = "";
		outEntry = "";

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsAttachmentGroup() || g.m_sOwnerWeapon != owner)
				continue;

			RK29_ResolvedEntry chosen = RK29_GroupAnswer.PickedEntry(g, picks);
			if (!chosen)
				continue;

			string entryId = EntryOfferingType(g, setup, type, chosen);
			if (entryId == "")
				continue;

			outGroup = g.m_sId;
			outEntry = entryId;
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Which of this weapon's groups could still supply a type - the row a missing prerequisite
	//! points at, picked or not. Empty when none offers it.
	protected static void FindOfferableTypeSource(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_KitSetup setup, string owner, string type,
		out string outGroup, out string outEntry)
	{
		outGroup = "";
		outEntry = "";

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsAttachmentGroup() || g.m_sOwnerWeapon != owner)
				continue;

			string entryId = EntryOfferingType(g, setup, type, null);
			if (entryId == "")
				continue;

			outGroup = g.m_sId;
			outEntry = entryId;
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! PruneUnmountable screens against the gun as authored and cannot see a conflict one pick
	//! creates for another (clear the muzzle and the M9 bayonet loses its required flash hider),
	//! which the engine then refuses at apply, silently. So this runs last, offer whole and every
	//! pick known. It clears no pick - a pick naming a blocked entry resolves to nothing on its own
	//! and comes back if the conflict does - and pick order does not decide the outcome.
	static void EnforceAttachmentLegality(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup)
	{
		array<string> owners = {};
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (g && g.IsAttachmentGroup() && g.m_sOwnerWeapon != ""
				&& !owners.Contains(g.m_sOwnerWeapon))
				owners.Insert(g.m_sOwnerWeapon);
		}

		foreach (string owner : owners)
		{
			ResourceName weapon = RK29_KitResolve.WeaponPrefabOfId(setup, owner);
			if (weapon == ResourceName.Empty)
				continue;

			foreach (RK29_ResolvedGroup g : groups)
			{
				if (!g || !g.IsAttachmentGroup() || g.m_sOwnerWeapon != owner)
					continue;

				// re-asked per group, because each is judged against a set that leaves its seat out
				array<string> mounted = EffectiveMountedTypes(groups, picks, setup, owner, weapon, g);
				BlockIllegalEntries(g, mounted, groups, picks, setup, owner);

				RK29_GroupResolver.DeriveSeatTypes(g, setup);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Mark every entry of one group that cannot be taken alongside `mounted`, and name what stands
	//! in its way. Nothing is removed - the row stays on screen, greyed.
	protected static void BlockIllegalEntries(notnull RK29_ResolvedGroup g,
		notnull array<string> mounted, notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string owner)
	{
		foreach (RK29_ResolvedEntry entry : g.m_aEntries)
		{
			if (!entry)
				continue;
			RK29_EntryAttachment att = RK29_EntryAttachment.Cast(entry.m_Def);
			if (!att)
				continue;
			RK29_AttachmentDef adef = setup.FindAttachmentDef(att.m_sAttachment);
			if (!adef || adef.m_sPrefab == ResourceName.Empty)
				continue;

			bool missing;
			string type;
			if (!RK29_KitCompose.AttachmentIllegalGiven(mounted, adef.m_sPrefab, missing, type))
				continue;

			entry.m_bBlocked = true;
			entry.m_bBlockedMissing = missing;
			// an obstruction is owned by whichever group picked the offending type; a missing
			// prerequisite by whichever group could still supply it
			if (missing)
				FindOfferableTypeSource(groups, setup, owner, type,
					entry.m_sBlockedGroup, entry.m_sBlockedEntry);
			else
				FindPickedTypeSource(groups, picks, setup, owner, type,
					entry.m_sBlockedGroup, entry.m_sBlockedEntry);
			// no log: this runs on every pick change, and the menu already names the culprit
		}
	}
}
