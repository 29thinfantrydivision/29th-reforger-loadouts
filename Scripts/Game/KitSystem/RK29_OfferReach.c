//------------------------------------------------------------------------------------------------
//! Every group a kit could offer under any picks. Only the config checker asks.
//------------------------------------------------------------------------------------------------
class RK29_OfferReach
{
	//------------------------------------------------------------------------------------------------
	static void CollectReachableGroupIds(notnull RK29_SideKit sideKit, notnull RK29_KitSetup setup,
		notnull array<string> outIds)
	{
		RK29_OfferContext ctx = RK29_OfferContext.EveryTagOn(sideKit, setup);

		array<ref RK29_ResolvedGroup> kitLevel = {};
		RK29_OfferBuilder.CollectOwnGroups(ctx, kitLevel);
		RK29_KitOffer.CollectIds(kitLevel, 0, outIds);

		foreach (RK29_ResolvedGroup g : kitLevel)
		{
			if (!g)
				continue;
			if (g.IsWeaponGroup())
				CollectGunReach(ctx, g, outIds);
			else if (g.IsGearSetPick())
				CollectGearSetReach(ctx, g, outIds);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectGunReach(notnull RK29_OfferContext ctx, notnull RK29_ResolvedGroup g,
		notnull array<string> outIds)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;
			RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e.m_Def);
			if (!gun)
				continue;
			RK29_WeaponDef def = ctx.m_Setup.m_Weapons.Find(gun.m_sWeapon);
			if (!def)
				continue;

			array<ref RK29_ResolvedGroup> pulled = {};
			RK29_GunOffer.OfferWeaponAmmo(ctx, def, pulled);
			RK29_GunOffer.OfferWeaponReferencedGroups(ctx, def, g.m_aAttachmentKinds, pulled);
			RK29_KitOffer.CollectIds(pulled, 0, outIds);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectGearSetReach(notnull RK29_OfferContext ctx, notnull RK29_ResolvedGroup host,
		notnull array<string> outIds)
	{
		foreach (RK29_ResolvedEntry setEntry : host.m_aEntries)
		{
			if (!setEntry)
				continue;

			array<ref RK29_ResolvedGroup> pulled = {};
			PullOneGearSet(ctx, host, setEntry.m_sId, "", "", pulled, outIds);

			RK29_ResolvedGroup variants = RK29_KitOffer.FindGroup(pulled, RK29_EntryGearSet.VariantIdOf(setEntry.m_sId));
			if (!variants)
				continue;
			foreach (RK29_ResolvedEntry variant : variants.m_aEntries)
			{
				if (!variant)
					continue;
				array<ref RK29_ResolvedGroup> pulledVariant = {};
				PullOneGearSet(ctx, host, setEntry.m_sId, variants.m_sId, variant.m_sId, pulledVariant, outIds);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void PullOneGearSet(notnull RK29_OfferContext ctx, notnull RK29_ResolvedGroup host,
		string setId, string variantGroupId, string variantId, notnull array<ref RK29_ResolvedGroup> pulled,
		notnull array<string> outIds)
	{
		array<ref RK29_ChoicePick> picks = {};
		RK29_ChoicePicks.AddPick(picks, host.m_sId, setId, 1);
		if (variantGroupId != "")
			RK29_ChoicePicks.AddPick(picks, variantGroupId, variantId, 1);

		pulled.Insert(host);
		RK29_GearSetOffer.PullGearSetOwnedGroups(ctx, picks, pulled);
		RK29_KitOffer.CollectIds(pulled, 1, outIds);
	}

	//------------------------------------------------------------------------------------------------
	//! For RK29_KitLint: the lists of that id that the guns and gear sets of a kit bring, each as far as
	//! its gun can take it, before any m_aContents.
	static void CollectPulledLists(notnull RK29_OfferContext ctx, string listId,
		notnull array<ref RK29_ResolvedGroup> kitLevel, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		RK29_ChoiceGroup def = ctx.m_Setup.m_ChoiceGroups.Find(listId);
		foreach (RK29_ResolvedGroup host : kitLevel)
		{
			if (!host || (!host.IsWeaponGroup() && !host.IsGearSetPick()))
				continue;
			foreach (RK29_ResolvedEntry e : host.m_aEntries)
			{
				if (!e)
					continue;
				RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e.m_Def);
				if (gearSet && gearSet.m_aVariants && RK29_EntryGearSet.VariantIdOf(e.m_sId) == listId)
					outGroups.Insert(RK29_GearSetOffer.VariantPickOf(ctx, host, e.m_sId, gearSet));

				RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e.m_Def);
				if (!gun || !RK29_AttachmentGroup.Cast(def) || !def.m_bEnabled
					|| !SlotBringsList(ctx, host, ctx.m_Setup.GunNames(gun.m_sWeapon), listId))
					continue;
				RK29_ResolvedGroup g = RK29_GroupResolver.ResolveGroup(ctx, def, gun.m_sWeapon);
				if (g.IsWhollyShed()
					|| RK29_GunOffer.PruneUnmountable(ctx, g, ctx.m_Setup.WeaponPrefab(gun.m_sWeapon)))
					outGroups.Insert(g);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool SlotBringsList(notnull RK29_OfferContext ctx, notnull RK29_ResolvedGroup slot,
		RK29_GunNames gun, string listId)
	{
		if (!slot.m_aAttachmentKinds)
			return false;

		foreach (string kind : slot.m_aAttachmentKinds)
		{
			string useId;
			if (ctx.ListInstead(gun, kind, useId) && useId == listId)
				return true;
		}
		return false;
	}
}
