//------------------------------------------------------------------------------------------------
//! Every group a kit could offer under any picks. Only the config checker asks.
//------------------------------------------------------------------------------------------------
class RK29_OfferReach
{
	//------------------------------------------------------------------------------------------------
	static void CollectReachableGroupIds(notnull RK29_SideKit sideKit, notnull RK29_KitSetup setup,
		notnull array<string> outIds)
	{
		string factionKey = sideKit.m_sSideFactionKey;
		RK29_KitComposition comp = sideKit.Composition();

		RK29_TagsOff withheld = new RK29_TagsOff();
		array<RK29_Override> overrides = {};
		RK29_KitOverrides.CollectOverrides(sideKit, comp, setup, overrides);
		array<RK29_OverrideSubstitute> subs = {};
		RK29_KitOverrides.CollectSubstitutions(sideKit, comp, setup, subs);

		array<ref RK29_ResolvedGroup> kitLevel = {};
		RK29_OfferBuilder.CollectKitOwnGroups(sideKit, comp, overrides, subs, setup, withheld, kitLevel);
		RK29_OverrideVerbs.ApplyContents(overrides, setup, withheld, factionKey, kitLevel);
		RK29_OverrideVerbs.ApplyOverrides(overrides, kitLevel);
		RK29_KitResolve.AppendGroupIds(kitLevel, 0, outIds);

		foreach (RK29_ResolvedGroup g : kitLevel)
		{
			if (!g)
				continue;
			if (g.IsWeaponGroup())
				CollectGunReach(sideKit, g, RK29_KitResolve.LoadOf(comp), overrides, setup, withheld, subs, factionKey, outIds);
			else if (g.IsGearSetPick())
				CollectGearSetReach(overrides, g, setup, withheld, factionKey, outIds);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectGunReach(notnull RK29_SideKit sideKit, notnull RK29_ResolvedGroup g,
		string load, notnull array<RK29_Override> overrides, notnull RK29_KitSetup setup,
		notnull RK29_TagsOff withheld, notnull array<RK29_OverrideSubstitute> subs, string factionKey,
		notnull array<string> outIds)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;
			RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e.m_Def);
			if (!gun)
				continue;
			RK29_WeaponDef def = setup.FindWeaponDef(gun.m_sWeapon);
			if (!def)
				continue;

			array<ref RK29_ResolvedGroup> pulled = {};
			RK29_GunOffer.OfferWeaponAmmo(sideKit, def, load, setup, withheld, factionKey, pulled);
			RK29_GunOffer.OfferWeaponReferencedGroups(sideKit, def, g.m_aAttachmentKinds, overrides, setup, withheld,
				subs, factionKey, pulled);
			RK29_KitResolve.AppendGroupIds(pulled, 0, outIds);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectGearSetReach(notnull array<RK29_Override> overrides,
		notnull RK29_ResolvedGroup host, notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld,
		string factionKey, notnull array<string> outIds)
	{
		foreach (RK29_ResolvedEntry setEntry : host.m_aEntries)
		{
			if (!setEntry)
				continue;

			array<ref RK29_ResolvedGroup> pulled = {};
			PullOneGearSet(overrides, host, setEntry.m_sId, "", "", setup, withheld, factionKey,
				pulled, outIds);

			RK29_ResolvedGroup variants = RK29_KitResolve.FindGroup(pulled, RK29_KitResolve.GearSetVariantIdOf(setEntry.m_sId));
			if (!variants)
				continue;
			foreach (RK29_ResolvedEntry variant : variants.m_aEntries)
			{
				if (!variant)
					continue;
				array<ref RK29_ResolvedGroup> pulledVariant = {};
				PullOneGearSet(overrides, host, setEntry.m_sId, variants.m_sId, variant.m_sId,
					setup, withheld, factionKey, pulledVariant, outIds);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void PullOneGearSet(notnull array<RK29_Override> overrides,
		notnull RK29_ResolvedGroup host, string setId, string variantGroupId, string variantId,
		notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld, string factionKey,
		notnull array<ref RK29_ResolvedGroup> pulled, notnull array<string> outIds)
	{
		array<ref RK29_ChoicePick> picks = {};
		RK29_ChoicePicks.AddPick(picks, host.m_sId, setId, 1);
		if (variantGroupId != "")
			RK29_ChoicePicks.AddPick(picks, variantGroupId, variantId, 1);

		pulled.Insert(host);
		RK29_GearSetOffer.PullGearSetOwnedGroups(overrides, setup, withheld, picks, factionKey, pulled);
		RK29_KitResolve.AppendGroupIds(pulled, 1, outIds);
	}

	//------------------------------------------------------------------------------------------------
	//! For RK29_KitLint: the lists of that id that the guns and gear sets of a kit bring, each as far as
	//! its gun can take it, before any m_aContents.
	static void CollectPulledLists(string listId, notnull array<ref RK29_ResolvedGroup> kitLevel,
		notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld,
		notnull array<RK29_OverrideSubstitute> subs, string factionKey,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		RK29_ChoiceGroup def = setup.FindChoiceGroup(listId);
		foreach (RK29_ResolvedGroup host : kitLevel)
		{
			if (!host || (!host.IsWeaponGroup() && !host.IsGearSetPick()))
				continue;
			foreach (RK29_ResolvedEntry e : host.m_aEntries)
			{
				if (!e)
					continue;
				RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e.m_Def);
				if (gearSet && gearSet.m_aVariants && RK29_KitResolve.GearSetVariantIdOf(e.m_sId) == listId)
					outGroups.Insert(RK29_GearSetOffer.VariantPickOf(setup, withheld, host, e.m_sId, gearSet, factionKey));

				RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e.m_Def);
				if (!gun || !RK29_AttachmentGroup.Cast(def) || RK29_KitResolve.IsParked(def)
					|| !SlotBringsList(host, subs, setup.GunNames(gun.m_sWeapon), listId))
					continue;
				RK29_ResolvedGroup g = RK29_GroupResolver.ResolveGroup(def, gun.m_sWeapon, factionKey, setup, withheld);
				if (RK29_KitResolve.IsWhollyShed(g)
					|| RK29_GunOffer.PruneUnmountable(g, RK29_KitResolve.WeaponPrefabOfId(setup, gun.m_sWeapon), setup, withheld))
					outGroups.Insert(g);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool SlotBringsList(notnull RK29_ResolvedGroup slot,
		notnull array<RK29_OverrideSubstitute> subs, RK29_GunNames gun, string listId)
	{
		if (!slot.m_aAttachmentKinds)
			return false;

		foreach (string kind : slot.m_aAttachmentKinds)
		{
			string useId;
			if (RK29_KitOverrides.SubstitutedGroupId(subs, gun, kind, useId) && useId == listId)
				return true;
		}
		return false;
	}
}
