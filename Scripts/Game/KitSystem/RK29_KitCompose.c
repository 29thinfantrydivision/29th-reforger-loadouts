//------------------------------------------------------------------------------------------------
//! Builds a kit from its composition file: name, traits and the guns of the body it was captured from.
//! Clothes and items are choice groups; the resolver lands those through the Emit methods here.
//------------------------------------------------------------------------------------------------
class RK29_KitCompose
{
	//! Read-only contract: the instance handed back is shared and lives for the session. Nothing may
	//! write to a composition or to anything hanging off one - entries, choice groups, override steps,
	//! UIInfo. A pass that needs to change one copies it first, as ResolveGroup does.
	protected static ref map<ResourceName, ref RK29_KitComposition> s_mCompositionCache
		= new map<ResourceName, ref RK29_KitComposition>();

	//------------------------------------------------------------------------------------------------
	static RK29_KitStruct Compose(notnull RK29_SideKit sideKit, notnull RK29_KitStruct captured)
	{
		RK29_KitComposition comp = LoadComposition(sideKit.m_sComposition);
		if (!comp)
		{
			Print(string.Format("[RK29] config ERROR - kit '%1' composes nothing: '%2' did not"
				+ " load as an RK29_KitComposition - the kit is not built",
				sideKit.m_sKitName, sideKit.m_sComposition), LogLevel.ERROR);
			return null;
		}

		RK29_KitStruct kit = new RK29_KitStruct();
		kit.m_sKitName    = captured.m_sKitName;
		kit.m_sFactionKey = captured.m_sFactionKey;
		kit.m_UIInfo      = captured.m_UIInfo;

		// the composition chain's statement wins over the captured body's
		if (comp.m_UIInfo)
			kit.m_UIInfo = comp.m_UIInfo;

		AddTraits(comp, kit);

		// Nothing else is seeded from the body: gear comes from the choice groups at resolve, and
		// apply strips every garment and equipment slot first, so a slot no group answers ends up
		// empty.
		return kit;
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
	//! here through RK29_KitIssue.ApplyItemGroup - so placement is decided once.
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
			round = setup.ResolveAlias(ammo.m_sAlias, kit.m_sFactionKey);
			typeId = setup.ResolveAliasType(ammo.m_sAlias);
			cargoOnly = setup.ResolveAliasCargoOnly(ammo.m_sAlias);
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

		RK29_ItemType type = setup.FindItemType(typeId);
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

	//------------------------------------------------------------------------------------------------
	//! Every cache declared at the head of this class - one left out composes last session's
	//! configs while the author debugs the new ones.
	static void ClearCaches()
	{
		RK29_GunFacts.ClearCaches();
		RK29_MagazineFacts.ClearCaches();
		RK29_Prefabs.ClearCaches();
		RK29_ZoomRange.ClearCaches();
		RK29_GarmentFacts.ClearCaches();
		s_mCompositionCache.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! Read once per session - see the read-only contract on s_mCompositionCache.
	static RK29_KitComposition LoadComposition(ResourceName res)
	{
		if (res == ResourceName.Empty)
			return null;

		RK29_KitComposition cached;
		if (s_mCompositionCache.Find(res, cached))
			return cached;

		Resource r = Resource.Load(res);
		if (!r.IsValid())
		{
			Print(string.Format("[RK29] config ERROR - composition not found: %1",
				res), LogLevel.ERROR);
			return null;
		}
		RK29_KitComposition comp = RK29_KitComposition.Cast(BaseContainerTools.CreateInstanceFromContainer(r.GetResource().ToBaseContainer()));
		if (!comp)
		{
			Print(string.Format("[RK29] config ERROR - not an RK29_KitComposition: %1",
				res), LogLevel.ERROR);
			return null;
		}

		s_mCompositionCache.Set(res, comp);
		return comp;
	}
}
