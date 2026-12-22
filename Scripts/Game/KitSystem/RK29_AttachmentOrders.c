//------------------------------------------------------------------------------------------------
//! What each gun is to have attached.
//------------------------------------------------------------------------------------------------
class RK29_AttachmentOrders
{
	//------------------------------------------------------------------------------------------------
	//! One attachment group's answer as an order, or NULL when the group did not answer. Answering
	//! is a named attachment the owner can mount, or a deliberate None (HasExplicitBarePick).
	//! Everything else says nothing, so groups sharing a seat cannot unseat each other.
	//!
	//! Bound to the owner's weapon slot; a group with no owner means the primary.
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
			// no weapon in slot 0, so there is no gun for this kit-level statement to speak about;
			// bound anyway it would aim at whatever the apply pass happens to seat there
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
	//! The prefab one attachment group answers with, gated by what the group's own weapon accepts;
	//! an ownerless group gates against the primary. Empty for a deliberate None, an unresolvable
	//! pick, and anything the gun refuses alike - the caller cannot tell those apart.
	protected static ResourceName ResolveAttachmentChoice(notnull RK29_KitStruct kit,
		notnull RK29_KitOffer offer, notnull RK29_ResolvedGroup g)
	{
		// the menu greys a blocked row rather than removing it, so a stale pick can still name it.
		// It falls to the default, as ApplyExclusiveItemGroup's does: the menu drops the pick and
		// previews the default, so answering None here would clear a seat the player saw filled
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

		// WeaponRejectsAttachment answers all three refusals: no seat, obstructed, prerequisite
		// missing
		if (RK29_GunFacts.WeaponRejectsAttachment(gun, mount))
		{
			Print(string.Format("[RK29] attachment '%1' dropped - %2 cannot mount it (%3)",
				att.m_sAttachment, RK29_ItemNames.Get(gun), kit.m_sKitName), LogLevel.WARNING);
			return ResourceName.Empty;
		}

		return mount;
	}

	//------------------------------------------------------------------------------------------------
	//! A prefab standing for this group's seat rather than for any answer to it: the first entry
	//! whose attachment definition resolves. Never mounted or carried - the apply pass asks
	//! FindSeatFor where it would go. Only a None needs it; a named attachment is its own probe.
	//!
	//! A prefab and not a declared slot-type string, because a string can be left empty, misspelt or
	//! pointed at the wrong family (smaw_optics did exactly that). Empty when the group offers no
	//! resolvable attachment, which callers read as "no seat to speak of".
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
	//! Every gun no optics group speaks for loses the sight its prefab arrived with, so the config
	//! stays the whole truth. An offer with no gun in it is a kit whose guns came from its kit file,
	//! and the primary is the one it can still speak for.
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
