//------------------------------------------------------------------------------------------------
//! What each gun is to have attached.
//------------------------------------------------------------------------------------------------
class RK29_AttachmentOrders
{
	//------------------------------------------------------------------------------------------------
	//! Null when the group did not answer: no attachment its gun can mount, and no None picked on purpose.
	//! Groups can share a seat, so one that says nothing must not clear it. A group with no owner speaks for
	//! slot 0.
	static RK29_AttachmentOrder AttachmentOrderFor(notnull RK29_KitStruct kit,
		notnull RK29_KitOffer offer, notnull RK29_ResolvedGroup g)
	{
		ResourceName prefab = ResolveAttachmentChoice(kit, offer, g);
		if (prefab == ResourceName.Empty && !RK29_ChoicePicks.HasExplicitBarePick(offer.m_aPicks, g.m_sId))
			return null;

		ResourceName probe = prefab;
		if (probe == ResourceName.Empty)
			probe = SeatProbeOf(g);
		if (probe == ResourceName.Empty)
			return null;

		int slot;
		if (!offer.Claims().SlotFor(g, slot))
			return null;
		if (!offer.Claims().m_mGuns.Contains(slot))
		{
			// no gun in slot 0 for this group to speak about
			RK29_Log.Once(string.Format("[RK29] ownerless attachment group '%1': no primary claimed"
				+ " slot 0 - dropping (%2)", g.m_sId, kit.m_sKitName), LogLevel.WARNING);
			return null;
		}

		RK29_AttachmentOrder order = new RK29_AttachmentOrder();
		order.m_sOwnerWeaponId = g.m_sOwnerWeapon;
		order.m_iOwnerSlot = slot;
		order.m_sPrefab = prefab;
		order.m_sProbe = probe;
		return order;
	}

	//------------------------------------------------------------------------------------------------
	//! Takes off what a gun's prefab arrives with but a fit rule or a tag keeps from it.
	static void ClearBarredFittedParts(notnull RK29_ResolvedKit resolved, notnull RK29_KitOffer offer)
	{
		RK29_OfferContext ctx = offer.m_Context;
		map<string, int> weaponSlots = offer.Claims().m_mSlotOfGun;
		foreach (int slot, ResourceName weaponPrefab : resolved.m_Kit.m_mWeapons)
		{
			string weaponId;
			for (int i = 0, n = weaponSlots.Count(); i < n; i++)
			{
				if (weaponSlots.GetElement(i) == slot)
					weaponId = weaponSlots.GetKey(i);
			}

			array<ResourceName> parts = RK29_GunFacts.FilledPartsOf(weaponPrefab);
			if (!parts)
				continue;

			foreach (int at, ResourceName part : parts)
			{
				if (!RK29_GroupResolver.IsPartRefused(ctx.m_Setup, weaponId, part) && (ctx.m_TagsOff.IsEmpty()
					|| !RK29_GroupResolver.IsFittedPartWithheld(ctx, offer.m_aGroups, weaponId, slot, weaponPrefab, at, part)))
					continue;

				RK29_AttachmentOrder order = new RK29_AttachmentOrder();
				order.m_sOwnerWeaponId = weaponId;
				order.m_iOwnerSlot = slot;
				order.m_sPrefab = ResourceName.Empty;
				order.m_sProbe = part;
				resolved.m_aOrders.Insert(order);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Empty for a None, an unresolved pick and one the gun refuses alike.
	protected static ResourceName ResolveAttachmentChoice(notnull RK29_KitStruct kit,
		notnull RK29_KitOffer offer, notnull RK29_ResolvedGroup g)
	{
		// a stale pick can name a blocked row; it falls to the default, as the menu shows it
		RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, offer.m_aPicks);
		if (!chosen)
			return ResourceName.Empty;

		RK29_EntryAttachment att = RK29_EntryAttachment.Cast(chosen.m_Def);
		if (!att)
			return ResourceName.Empty;

		ResourceName mount = chosen.Mount();
		if (mount == ResourceName.Empty)
		{
			Print(string.Format("[RK29] config ERROR - attachment '%1' has no catalog prefab"
				+ " (%2)", att.m_sAttachment, kit.m_sKitName), LogLevel.ERROR);
			return ResourceName.Empty;
		}

		ResourceName gun = kit.m_sPrimaryWeapon;
		if (g.m_sOwnerWeapon != "")
			gun = offer.m_Context.m_Setup.WeaponPrefab(g.m_sOwnerWeapon);

		if (RK29_GunFacts.WeaponRejectsAttachment(gun, mount))
		{
			Print(string.Format("[RK29] attachment '%1' dropped - %2 cannot mount it (%3)",
				att.m_sAttachment, RK29_ItemNames.Get(gun), kit.m_sKitName), LogLevel.WARNING);
			return ResourceName.Empty;
		}

		return mount;
	}

	//------------------------------------------------------------------------------------------------
	//! A prefab that stands for the group's seat, so that a None can say which seat to empty; never mounted.
	//! Not a slot type in the config, because that can be empty, misspelled or of the wrong family. Empty
	//! when no attachment in the group resolves.
	protected static ResourceName SeatProbeOf(notnull RK29_ResolvedGroup g)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e && e.Mount() != ResourceName.Empty)
				return e.Mount();
		}
		return ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! A gun no optics group speaks for loses the sight its prefab arrived with. An offer with no gun in it
	//! still gets the order for slot 0.
	static void AddIronsOnlyOrders(notnull RK29_ResolvedKit resolved, RK29_KitOffer offer)
	{
		array<int> bare = {};
		if (offer)
		{
			foreach (string gun, int claimed : offer.Claims().m_mSlotOfGun)
				bare.Insert(claimed);
		}
		if (bare.IsEmpty())
			bare.Insert(0);

		if (offer)
		{
			foreach (RK29_ResolvedGroup g : offer.m_aGroups)
			{
				int covered;
				if (g && g.m_bIsOpticsPoint && offer.Claims().SlotFor(g, covered))
					bare.RemoveItemOrdered(covered);
			}
		}

		foreach (int slot : bare)
		{
			RK29_AttachmentOrder ironsOnly = new RK29_AttachmentOrder();
			ironsOnly.m_iOwnerSlot = slot;
			resolved.m_aOrders.Insert(ironsOnly);
		}
	}
}
