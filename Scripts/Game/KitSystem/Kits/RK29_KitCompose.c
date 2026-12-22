//------------------------------------------------------------------------------------------------
//! Gives a kit the UIInfo and traits its composition file states, and turns resolved rows into what it wears
//! and carries.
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

		if (comp.m_UIInfo)
			kit.m_UIInfo = comp.m_UIInfo;

		AddTraits(comp, kit);

		// no gear comes from the body: the choice groups give all of it, and the apply strips the rest
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! NONE is the zero value, so an unfilled row reads as one.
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
	//! Every group's picks come through here. Where a carried row goes and what it gives way to is up to its
	//! item type: the row's own when it names a prefab, else its alias's.
	static void EmitAmmo(notnull RK29_KitStruct kit, array<ref RK29_WeaponAmmo> ammoList,
		notnull RK29_KitSetup setup)
	{
		if (!ammoList)
			return;

		foreach (RK29_WeaponAmmo ammo : ammoList)
		{
			if (!ammo)
				continue;

			if (ammo.m_sSlot != "")
				EmitWornRow(kit, ammo, setup);
			else
				EmitCarriedRow(kit, ammo, setup);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void EmitWornRow(notnull RK29_KitStruct kit, notnull RK29_WeaponAmmo ammo,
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
	protected static void EmitCarriedRow(notnull RK29_KitStruct kit, notnull RK29_WeaponAmmo ammo,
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
