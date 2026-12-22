//------------------------------------------------------------------------------------------------
//! The groups a gun brings with it: its ammunition and its attachments.
//------------------------------------------------------------------------------------------------
class RK29_GunOffer
{
	//------------------------------------------------------------------------------------------------
	//! The groups each chosen weapon brings: its ammunition, then its slot's attachments. The bound is
	//! snapshotted before the walk - what this pass appends must not itself be walked.
	static void PullWeaponOwnedGroups(notnull RK29_SideKit sideKit, string load,
		notnull array<RK29_Override> overrides, notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld,
		notnull array<RK29_OverrideSubstitute> subs, array<ref RK29_ChoicePick> picks,
		string factionKey, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		array<ref RK29_ResolvedGroup> kitLevel = {};
		foreach (RK29_ResolvedGroup snap : outGroups)
			kitLevel.Insert(snap);
		foreach (RK29_ResolvedGroup g : kitLevel)
		{
			if (!g || !g.IsWeaponGroup())
				continue;

			RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, picks);
			if (!chosen)
				continue;
			RK29_EntryWeapon weaponEntry = RK29_EntryWeapon.Cast(chosen.m_Def);
			if (!weaponEntry)
				continue;

			RK29_WeaponDef def = setup.FindWeaponDef(weaponEntry.m_sWeapon);
			if (!def)
				continue;

			OfferWeaponAmmo(sideKit, def, load, setup, withheld, factionKey, outGroups);
			OfferWeaponReferencedGroups(sideKit, def, g.m_aAttachmentKinds, overrides, setup, withheld,
				subs, factionKey, outGroups);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void OfferWeaponAmmo(notnull RK29_SideKit sideKit, notnull RK29_WeaponDef def,
		string load, notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld, string factionKey,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		array<string> rows = {};
		RK29_AmmoOffer.RowsOf(setup, sideKit, def, rows);
		foreach (string row : rows)
		{
			RK29_AmmoOffer offer = RK29_AmmoOffer.Make(setup, sideKit, def, row, load);
			if (!offer)
				continue;

			RK29_ResolvedGroup g = RK29_GroupResolver.ResolveGroup(offer.m_Group, def.m_sId, factionKey, setup, withheld);
			if (RK29_KitResolve.IsWhollyShed(g))
				continue;

			if (RK29_KitResolve.FindGroup(outGroups, g.m_sId))
			{
				RK29_KitResolve.ComplainOnce(string.Format("[RK29] config WARNING - ammunition '%1' offered twice (%2),"
					+ " keeping the first - '%3' gets none of its own", g.m_sId, sideKit.m_sKitName,
					def.m_sId), LogLevel.WARNING);
				continue;
			}

			g.m_bAmmo = true;
			offer.SettleStart(g);
			outGroups.Insert(g);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The attachment lists of the kit slot a gun was picked in, screened against what this gun can
	//! mount.
	static void OfferWeaponReferencedGroups(notnull RK29_SideKit sideKit,
		notnull RK29_WeaponDef def, array<string> slotKinds, notnull array<RK29_Override> overrides,
		notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld,
		notnull array<RK29_OverrideSubstitute> subs, string factionKey,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		if (!slotKinds)
			return;

		RK29_GunNames gunNames = setup.GunNames(def.m_sId);
		foreach (string gid : slotKinds)
		{
			if (gid == "")
				continue;

			// substitution before the duplicate check: the offer knows a group by the id it ends up
			// with, so two guns naming one id stop colliding once a substitution moves one
			string useId;
			if (!RK29_KitOverrides.SubstitutedGroupId(subs, gunNames, gid, useId))
				continue;

			if (RK29_KitResolve.FindGroup(outGroups, useId))
			{
				RK29_KitResolve.ComplainOnce(string.Format("[RK29] config WARNING - group '%1' offered twice (%2),"
					+ " keeping the first", useId, sideKit.m_sKitName), LogLevel.WARNING);
				continue;
			}
			RK29_ChoiceGroup gdef = setup.FindChoiceGroup(useId);
			if (!gdef)
			{
				RK29_KitResolve.ComplainOnce(string.Format("[RK29] config ERROR - choice group '%1' referenced by"
					+ " weapon '%2' is not in any catalog",
					useId, def.m_sId), LogLevel.ERROR);
				continue;
			}
			if (RK29_KitResolve.IsParked(gdef))
				continue;
			RK29_ResolvedGroup weaponGroup = RK29_GroupResolver.ResolveGroup(gdef, def.m_sId, factionKey, setup,
				withheld);
			if (RK29_KitResolve.IsWhollyShed(weaponGroup))
				continue;

			// before the prune, so the part a gun comes with is put back whatever a kit takes out
			RK29_OverrideVerbs.ApplyContentsTo(weaponGroup, overrides, setup, withheld, factionKey);

			// what makes broad group refs safe to author: an M60 given the rifle optics group
			// simply shows no optic section
			if (!PruneUnmountable(weaponGroup,
				RK29_KitResolve.WeaponPrefabOfId(setup, def.m_sId), setup, withheld))
				continue;

			outGroups.Insert(weaponGroup);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Drops the entries of an attachment group the given weapon cannot mount or an attachment rule keeps
	//! off it. Returns FALSE when the group is left with no entry - the caller then skips it
	//! entirely.
	static bool PruneUnmountable(notnull RK29_ResolvedGroup group,
		ResourceName weaponPrefab, notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld)
	{
		if (weaponPrefab == ResourceName.Empty || !group.IsAttachmentGroup())
			return true;

		RK29_FitRuleIndex fitRules = setup.FitRules();
		for (int i = group.m_aEntries.Count() - 1; i >= 0; i--)
		{
			RK29_ResolvedEntry entry = group.m_aEntries[i];
			if (!entry)
				continue;
			RK29_EntryAttachment att = RK29_EntryAttachment.Cast(entry.m_Def);
			if (!att)
				continue;

			RK29_AttachmentDef adef = setup.FindAttachmentDef(att.m_sAttachment);
			if (adef && adef.m_sPrefab != ResourceName.Empty
				&& !RK29_KitCompose.WeaponRejectsAttachment(weaponPrefab, adef.m_sPrefab))
			{
				string fitRule = fitRules.RefusingRule(adef, group.m_OwnerNames);
				if (fitRule == "")
					continue;
				if (group.m_aDefaultList.Contains(entry.m_sId))
				{
					group.m_sFitRefusedStart = entry.m_sId;
					group.m_sFitRule = fitRule;
				}
			}

			// RemoveOrdered, not Remove: Remove swap-drops the last entry into the hole, and entry
			// order is the row order the player reads
			group.m_aEntries.RemoveOrdered(i);
		}

		// the seat this group speaks for is the seat its survivors fill
		RK29_GroupResolver.DeriveSeatTypes(group, setup);
		OfferStandardPart(group, weaponPrefab, setup, withheld);

		return !group.m_aEntries.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainOfLostFitStarts(notnull array<ref RK29_ResolvedGroup> groups)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.m_sFitRefusedStart == "" || RK29_KitResolve.HasFlaggedDefault(g) || g.NamedStart() != "")
				continue;

			RK29_KitResolve.ComplainOnce(string.Format("[RK29] config ERROR - attachment rule '%1' takes start '%2' off gun"
				+ " '%3', and list '%4' has no other start that fits it - name one in its m_aDefaultList",
				g.m_sFitRule, g.m_sFitRefusedStart, g.m_sOwnerWeapon, g.m_sId), LogLevel.ERROR);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A seat the gun comes with filled starts on that part and has no None: None would strip it,
	//! and a muzzle without its flash hider is not something anyone means to pick. Not when a tag
	//! or an attachment rule keeps that part off the gun.
	protected static void OfferStandardPart(notnull RK29_ResolvedGroup group,
		ResourceName weaponPrefab, notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld)
	{
		ResourceName part = RK29_KitCompose.StandardPartFor(weaponPrefab, group.m_aSeatTypes);
		if (part == ResourceName.Empty
			|| RK29_GroupResolver.IsPartWithheld(setup, group, part, withheld)
			|| RK29_GroupResolver.IsPartRefused(setup, group.m_sOwnerWeapon, part))
			return;

		group.m_bAllowEmpty = false;

		RK29_ResolvedEntry standard;
		foreach (RK29_ResolvedEntry e : group.m_aEntries)
		{
			if (!e)
				continue;
			RK29_AttachmentDef def = RK29_KitResolve.AttachmentDefOf(setup, e);
			if (def && RK29_KitCompose.SamePrefab(def.m_sPrefab, part))
				standard = e;
		}

		if (!standard)
		{
			RK29_EntryAttachment made = new RK29_EntryAttachment();
			made.m_sId = RK29_KitResolve.STANDARD_ENTRY;
			made.m_sAttachment = setup.StandardPartId(part);
			standard = RK29_KitResolve.ResolveEntry(made);
			group.m_aEntries.InsertAt(standard, 0);
			RK29_GroupResolver.DeriveSeatTypes(group, setup);
		}

		RK29_KitResolve.StartOnStandard(group, standard);
	}
}
