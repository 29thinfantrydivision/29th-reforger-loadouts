//------------------------------------------------------------------------------------------------
//! The groups a gun brings with it: its ammunition and its attachments.
//------------------------------------------------------------------------------------------------
class RK29_GunOffer
{
	//------------------------------------------------------------------------------------------------
	//! The groups each chosen weapon brings: its ammunition, then its slot's attachments. The bound is
	//! snapshotted before the walk - what this pass appends must not itself be walked.
	static void PullWeaponOwnedGroups(notnull RK29_OfferContext ctx, array<ref RK29_ChoicePick> picks,
		notnull array<ref RK29_ResolvedGroup> outGroups)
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

			RK29_WeaponDef def = ctx.m_Setup.m_Weapons.Find(weaponEntry.m_sWeapon);
			if (!def)
				continue;

			OfferWeaponAmmo(ctx, def, outGroups);
			OfferWeaponReferencedGroups(ctx, def, g.m_aAttachmentKinds, outGroups);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void OfferWeaponAmmo(notnull RK29_OfferContext ctx, notnull RK29_WeaponDef def,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		array<string> rows = {};
		RK29_AmmoOffer.RowsOf(ctx.m_Setup, ctx.m_SideKit, def, rows);
		foreach (string row : rows)
		{
			RK29_AmmoOffer offer = RK29_AmmoOffer.Make(ctx.m_Setup, ctx.m_SideKit, def, row, ctx.Load());
			if (!offer)
				continue;

			RK29_ResolvedGroup g = RK29_GroupResolver.ResolveGroup(ctx, offer.m_Group, def.m_sId);
			if (g.IsWhollyShed())
				continue;

			if (RK29_KitOffer.FindGroup(outGroups, g.m_sId))
			{
				RK29_Log.Once(string.Format("[RK29] config WARNING - ammunition '%1' offered twice (%2),"
					+ " keeping the first - '%3' gets none of its own", g.m_sId, ctx.m_SideKit.m_sKitName,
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
	static void OfferWeaponReferencedGroups(notnull RK29_OfferContext ctx, notnull RK29_WeaponDef def,
		array<string> slotKinds, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		if (!slotKinds)
			return;

		RK29_GunNames gunNames = ctx.m_Setup.GunNames(def.m_sId);
		foreach (string gid : slotKinds)
		{
			if (gid == "")
				continue;

			// substitution before the duplicate check: the offer knows a group by the id it ends up
			// with, so two guns naming one id stop colliding once a substitution moves one
			string useId;
			if (!ctx.ListInstead(gunNames, gid, useId))
				continue;

			if (RK29_KitOffer.FindGroup(outGroups, useId))
			{
				RK29_Log.Once(string.Format("[RK29] config WARNING - group '%1' offered twice (%2),"
					+ " keeping the first", useId, ctx.m_SideKit.m_sKitName), LogLevel.WARNING);
				continue;
			}
			RK29_ChoiceGroup gdef = ctx.m_Setup.m_ChoiceGroups.Find(useId);
			if (!gdef)
			{
				RK29_Log.Once(string.Format("[RK29] config ERROR - choice group '%1' referenced by"
					+ " weapon '%2' is not in any catalog",
					useId, def.m_sId), LogLevel.ERROR);
				continue;
			}
			if (!gdef.m_bEnabled)
				continue;
			RK29_ResolvedGroup weaponGroup = RK29_GroupResolver.ResolveGroup(ctx, gdef, def.m_sId);
			if (weaponGroup.IsWhollyShed())
				continue;

			// before the prune, so the part a gun comes with is put back whatever a kit takes out
			RK29_OverrideVerbs.ApplyContentsTo(ctx, weaponGroup);

			// what makes broad group refs safe to author: an M60 given the rifle optics group
			// simply shows no optic section
			if (!PruneUnmountable(ctx, weaponGroup, ctx.m_Setup.WeaponPrefab(def.m_sId)))
				continue;

			outGroups.Insert(weaponGroup);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Drops the entries of an attachment group the given weapon cannot mount or an attachment rule keeps
	//! off it. Returns FALSE when the group is left with no entry - the caller then skips it
	//! entirely.
	static bool PruneUnmountable(notnull RK29_OfferContext ctx, notnull RK29_ResolvedGroup group,
		ResourceName weaponPrefab)
	{
		if (weaponPrefab == ResourceName.Empty || !group.IsAttachmentGroup())
			return true;

		RK29_FitRuleIndex fitRules = ctx.m_Setup.FitRules();
		for (int i = group.m_aEntries.Count() - 1; i >= 0; i--)
		{
			RK29_ResolvedEntry entry = group.m_aEntries[i];
			if (!entry)
				continue;
			if (!RK29_EntryAttachment.Cast(entry.m_Def))
				continue;

			ResourceName mount = entry.Mount();
			if (mount != ResourceName.Empty && !RK29_GunFacts.WeaponRejectsAttachment(weaponPrefab, mount))
			{
				string fitRule = fitRules.RefusingRule(entry.m_Attachment, group.m_OwnerNames);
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
		group.DeriveSeatTypes();
		OfferStandardPart(ctx, group, weaponPrefab);

		return !group.m_aEntries.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainOfLostFitStarts(notnull array<ref RK29_ResolvedGroup> groups)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.m_sFitRefusedStart == "" || g.HasFlaggedDefault() || g.NamedStart() != "")
				continue;

			RK29_Log.Once(string.Format("[RK29] config ERROR - attachment rule '%1' takes start '%2' off gun"
				+ " '%3', and list '%4' has no other start that fits it - name one in its m_aDefaultList",
				g.m_sFitRule, g.m_sFitRefusedStart, g.m_sOwnerWeapon, g.m_sId), LogLevel.ERROR);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A seat the gun comes with filled starts on that part and has no None: None would strip it,
	//! and a muzzle without its flash hider is not something anyone means to pick. Not when a tag
	//! or an attachment rule keeps that part off the gun.
	protected static void OfferStandardPart(notnull RK29_OfferContext ctx, notnull RK29_ResolvedGroup group,
		ResourceName weaponPrefab)
	{
		ResourceName part = RK29_GunFacts.StandardPartFor(weaponPrefab, group.m_aSeatTypes);
		if (part == ResourceName.Empty
			|| RK29_GroupResolver.IsPartWithheld(ctx, group, part)
			|| RK29_GroupResolver.IsPartRefused(ctx.m_Setup, group.m_sOwnerWeapon, part))
			return;

		group.m_bAllowEmpty = false;

		RK29_ResolvedEntry standard;
		foreach (RK29_ResolvedEntry e : group.m_aEntries)
		{
			if (!e)
				continue;
			RK29_AttachmentDef def = e.m_Attachment;
			if (def && RK29_Prefabs.SamePrefab(def.m_sPrefab, part))
				standard = e;
		}

		if (!standard)
		{
			RK29_EntryAttachment made = new RK29_EntryAttachment();
			made.m_sId = RK29_ResolvedGroup.STANDARD_ENTRY;
			made.m_sAttachment = ctx.m_Setup.StandardPartId(part);
			standard = RK29_ResolvedEntry.Make(made, ctx.m_Setup, "");
			group.m_aEntries.InsertAt(standard, 0);
			group.DeriveSeatTypes();
		}

		group.StartOnStandard(standard);
	}
}
