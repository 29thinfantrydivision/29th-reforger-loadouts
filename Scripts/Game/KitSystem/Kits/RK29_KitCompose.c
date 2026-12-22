//------------------------------------------------------------------------------------------------
//! Builds a kit from its composition file: name, traits and the guns of the body it was captured from.
//! Clothes and items are choice groups; the resolver lands those through the Emit methods here.
//------------------------------------------------------------------------------------------------
class RK29_KitCompose
{
	//------------------------------------------------------------------------------------------------
	static bool Compose(notnull RK29_SideKit sideKit, notnull RK29_KitStruct kit)
	{
		RK29_KitComposition comp = RK29_ConfigLoader.LoadComposition(sideKit.m_sComposition);
		if (!comp)
		{
			Print(string.Format("[RK29] config ERROR - kit '%1' composes nothing: '%2' did not"
				+ " load as an RK29_KitComposition - the kit is not built",
				sideKit.m_sKitName, sideKit.m_sComposition), LogLevel.ERROR);
			return false;
		}

		// the composition chain's statement wins over the captured body's
		if (comp.m_UIInfo)
			kit.m_UIInfo = comp.m_UIInfo;

		AddTraits(comp, kit);

		// Nothing else is seeded from the body: gear comes from the choice groups at resolve, and
		// apply strips every garment and equipment slot first, so a slot no group answers ends up
		// empty.
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Config alone - the captured prefab's own labels are the engine's business. NONE is the zero
	//! value, so an unfilled row reads as one; RK29_LintRosters.VerifyKitLines names it.
	static void AddTraits(notnull RK29_KitParts parts, notnull RK29_KitStruct kit)
	{
		if (!parts.m_aTraits)
			return;

		foreach (RK29_ETrait trait : parts.m_aTraits)
		{
			if (trait != RK29_ETrait.NONE && !kit.m_aTraits.Contains(trait))
				kit.m_aTraits.Insert(trait);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! An ammo list into item batches, and the choice path's only exit - every group's picks arrive
	//! here through RK29_KitIssue - so placement is decided once.
	//!
	//! Where a row goes and what it gives way to is its item type's answer alone: the row's own type
	//! (a row naming a prefab), else the alias's.
	static void EmitAmmo(notnull RK29_KitStruct kit, array<ref RK29_WeaponAmmo> ammoList,
		notnull RK29_KitSetup setup)
	{
		if (!ammoList)
			return;

		foreach (RK29_WeaponAmmo ammo : ammoList)
		{
			if (!ammo)
				continue;

			// a worn row never becomes a batch and never reaches the placement solver - it goes
			// straight to the slot map it named. One place turns a resolved row into kit content.
			if (ammo.m_sSlot != "")
				EmitWornRow(kit, ammo, setup);
			else
				EmitCarriedRow(kit, ammo, setup);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void EmitWornRow(notnull RK29_KitStruct kit, notnull RK29_WeaponAmmo ammo,
		notnull RK29_KitSetup setup)
	{
		ResourceName worn = ammo.m_sPrefab;
		if (worn == ResourceName.Empty && ammo.m_sAlias != "")
			worn = setup.ResolveAlias(ammo.m_sAlias, kit.m_sFactionKey);
		if (worn == ResourceName.Empty)
		{
			Print(string.Format("[RK29] config ERROR - worn entry for slot '%1' does"
				+ " not resolve for faction %2 (%3)",
				ammo.m_sSlot, kit.m_sFactionKey, kit.m_sKitName), LogLevel.ERROR);
			return;
		}

		if (ammo.m_bClothing)
			kit.m_mClothing.Set(ammo.m_sSlot, worn);
		else if (ammo.m_sGarmentSlot != "")
			kit.m_mGarmentAttachments.Set(RK29_KitStruct.GarmentSlotKey(ammo.m_sGarmentSlot, ammo.m_sSlot), worn);
		else
			kit.m_mEquipment.Set(ammo.m_sSlot, worn);
	}

	//------------------------------------------------------------------------------------------------
	static void EmitCarriedRow(notnull RK29_KitStruct kit, notnull RK29_WeaponAmmo ammo,
		notnull RK29_KitSetup setup)
	{
		ResourceName round = ammo.m_sPrefab;
		string typeId = ammo.m_sType;
		bool cargoOnly = false;
		if (round == ResourceName.Empty && ammo.m_sAlias != "")
		{
			typeId = "";
			RK29_ItemAlias alias = setup.m_Aliases.Find(ammo.m_sAlias);
			if (alias)
			{
				round = alias.PrefabFor(kit.m_sFactionKey);
				typeId = alias.m_sType;
				cargoOnly = alias.m_bCargoOnly;
			}
			if (round == ResourceName.Empty)
				Print(string.Format("[RK29] config ERROR - '%1' is not an item alias (%2)",
					ammo.m_sAlias, kit.m_sKitName), LogLevel.ERROR);
		}

		if (round == ResourceName.Empty)
			return;

		int rounds = ammo.m_iCount;
		if (rounds < 1)
			rounds = 1;

		RK29_KitItemBatch batch = new RK29_KitItemBatch();

		RK29_ItemType type = setup.m_ItemTypes.Find(typeId);
		if (type)
		{
			batch.m_aPreferred = type.m_aPreferredContainers;
			batch.m_iKeepRank = type.m_iKeepRank;
		}

		batch.m_bCargoOnly = cargoOnly;

		for (int i = 0; i < rounds; i++)
			batch.m_aPrefabs.Insert(round);
		kit.m_aItems.Insert(batch);
	}
}
