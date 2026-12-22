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
		notnull RK29_ResolvedGroup g, array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup,
		ResourceName ownerPrefab, notnull map<string, int> weaponSlots)
	{
		ResourceName prefab = ResolveAttachmentChoice(kit, g, picks, setup, ownerPrefab);
		if (prefab == ResourceName.Empty && !RK29_ChoicePicks.HasExplicitBarePick(picks, g.m_sId))
			return null;

		ResourceName probe = prefab;
		if (probe == ResourceName.Empty)
			probe = SeatProbeOf(g, setup);
		if (probe == ResourceName.Empty)
			return null;

		int slot = 0;
		if (g.m_sOwnerWeapon != "")
		{
			if (!weaponSlots.Find(g.m_sOwnerWeapon, slot))
				return null;
		}
		else if (!RK29_WeaponClaims.AnyWeaponClaimedSlot(weaponSlots, 0))
		{
			// no weapon in slot 0, so there is no gun for this kit-level statement to speak about;
			// bound anyway it would aim at whatever the apply pass happens to seat there
			RK29_KitResolve.ComplainOnce(string.Format("[RK29] ownerless attachment group '%1': no primary claimed"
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
	static void ClearBarredFittedParts(notnull RK29_KitStruct kit,
		notnull array<ref RK29_ResolvedGroup> groups, notnull RK29_KitSetup setup,
		notnull map<string, int> weaponSlots, notnull RK29_TagsOff withheld,
		notnull array<ref RK29_AttachmentOrder> outOrders)
	{
		foreach (int slot, ResourceName weaponPrefab : kit.m_mWeapons)
		{
			string weaponId;
			for (int i = 0, n = weaponSlots.Count(); i < n; i++)
			{
				if (weaponSlots.GetElement(i) == slot)
					weaponId = weaponSlots.GetKey(i);
			}

			array<ResourceName> parts = RK29_KitCompose.FilledPartsOf(weaponPrefab);
			if (!parts)
				continue;

			foreach (int at, ResourceName part : parts)
			{
				if (!RK29_GroupResolver.IsPartRefused(setup, weaponId, part) && (withheld.IsEmpty()
					|| !RK29_GroupResolver.IsFittedPartWithheld(setup, groups, weaponId, slot, weaponPrefab, at, part, withheld)))
					continue;

				RK29_AttachmentOrder order = new RK29_AttachmentOrder();
				order.m_sOwnerWeaponId = weaponId;
				order.m_iOwnerSlot = slot;
				order.m_sPrefab = ResourceName.Empty;
				order.m_sProbe = part;
				outOrders.Insert(order);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The prefab one attachment group answers with, gated by what the group's own weapon accepts;
	//! an ownerless group gates against the primary. Empty for a deliberate None, an unresolvable
	//! pick, and anything the gun refuses alike - the caller cannot tell those apart.
	protected static ResourceName ResolveAttachmentChoice(notnull RK29_KitStruct kit,
		notnull RK29_ResolvedGroup g, array<ref RK29_ChoicePick> picks,
		notnull RK29_KitSetup setup, ResourceName ownerPrefab)
	{
		// the menu greys a blocked row rather than removing it, so a stale pick can still name it.
		// It falls to the default, as ApplyExclusiveItemGroup's does: the menu drops the pick and
		// previews the default, so answering None here would clear a seat the player saw filled
		RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, picks);
		if (!chosen)
			return ResourceName.Empty;

		RK29_EntryAttachment att = RK29_EntryAttachment.Cast(chosen.m_Def);
		if (!att)
			return ResourceName.Empty;

		RK29_AttachmentDef def = setup.FindAttachmentDef(att.m_sAttachment);
		if (!def || def.m_sPrefab == ResourceName.Empty)
		{
			Print(string.Format("[RK29] config ERROR - attachment '%1' has no catalog prefab"
				+ " (%2)", att.m_sAttachment, kit.m_sKitName), LogLevel.ERROR);
			return ResourceName.Empty;
		}

		ResourceName gun = ownerPrefab;
		if (gun == ResourceName.Empty)
			gun = kit.m_sPrimaryWeapon;

		// WeaponRejectsAttachment answers all three refusals: no seat, obstructed, prerequisite
		// missing
		if (RK29_KitCompose.WeaponRejectsAttachment(gun, def.m_sPrefab))
		{
			Print(string.Format("[RK29] attachment '%1' dropped - %2 cannot mount it (%3)",
				att.m_sAttachment, RK29_ItemNames.Get(gun), kit.m_sKitName), LogLevel.WARNING);
			return ResourceName.Empty;
		}

		return def.m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	//! A prefab standing for this group's seat rather than for any answer to it: the first entry
	//! whose attachment definition resolves. Never mounted or carried - the apply pass asks
	//! FindSeatFor where it would go. Only a None needs it; a named attachment is its own probe.
	//!
	//! A prefab and not a declared slot-type string, because a string can be left empty, misspelt or
	//! pointed at the wrong family (smaw_optics did exactly that). Empty when the group offers no
	//! resolvable attachment, which callers read as "no seat to speak of".
	protected static ResourceName SeatProbeOf(notnull RK29_ResolvedGroup g, notnull RK29_KitSetup setup)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;
			RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e.m_Def);
			if (!att)
				continue;

			RK29_AttachmentDef def = setup.FindAttachmentDef(att.m_sAttachment);
			if (def && def.m_sPrefab != ResourceName.Empty)
				return def.m_sPrefab;
		}
		return ResourceName.Empty;
	}
}
