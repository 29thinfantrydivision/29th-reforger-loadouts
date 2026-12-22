//------------------------------------------------------------------------------------------------
//! Reads the config files. The setup it hands back is complete: every catalog merged, every gun list
//! and clothes list of every kit built. Nothing adds to it afterwards.
//------------------------------------------------------------------------------------------------
class RK29_ConfigLoader
{
	protected static const ResourceName SETUP_CONF = "{AB29C0FFEEB20030}Configs/KitSystem/RK29_KitSetup.conf";

	protected static ref map<ResourceName, ref RK29_KitComposition> s_mCompositions
		= new map<ResourceName, ref RK29_KitComposition>();

	//------------------------------------------------------------------------------------------------
	static void ClearCaches()
	{
		s_mCompositions.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! A config file's root object, null when the file is missing or unreadable.
	static Managed LoadRoot(ResourceName source)
	{
		Resource loaded = Resource.Load(source);
		if (!loaded.IsValid())
			return null;

		return BaseContainerTools.CreateInstanceFromContainer(loaded.GetResource().ToBaseContainer());
	}

	//------------------------------------------------------------------------------------------------
	static RK29_KitSetup Load()
	{
		RK29_KitSetup setup = RK29_KitSetup.Cast(LoadRoot(SETUP_CONF));
		if (!setup)
		{
			Print("[RK29] RK29_KitSetup.conf missing/unreadable - customization disabled, kits still counted", LogLevel.WARNING);
			setup = new RK29_KitSetup();
		}

		Merge(setup, setup.m_aSideConfigs, RK29_SideSetup, "side");
		Merge(setup, setup.m_aItemTypeConfigs, RK29_ItemTypeCatalog, "item type");
		Merge(setup, setup.m_aAliasConfigs, RK29_ItemAliasCatalog, "alias");
		Merge(setup, setup.m_aMagazineConfigs, RK29_MagazineCatalog, "magazine");
		Merge(setup, setup.m_aAmmoLoadConfigs, RK29_AmmoLoadCatalog, "ammunition amount");
		Merge(setup, setup.m_aWeaponConfigs, RK29_WeaponCatalog, "weapon");
		Merge(setup, setup.m_aChoiceConfigs, RK29_ChoiceGroupCatalog, "choice group");
		Merge(setup, setup.m_aOverrideConfigs, RK29_OverrideCatalog, "override");
		Merge(setup, setup.m_aAttachmentConfigs, RK29_AttachmentCatalog, "attachment");
		Merge(setup, setup.m_aGarmentConfigs, RK29_GarmentCatalog, "garment");
		Merge(setup, setup.m_aTagConfigs, RK29_TagCatalog, "tag");
		Merge(setup, setup.m_aFitRuleConfigs, RK29_FitRuleCatalog, "fit rule");
		MergeVersions(setup.m_aWeaponVersionConfigs, setup.m_WeaponVersions, "weapon version");
		MergeVersions(setup.m_aAttachmentVersionConfigs, setup.m_AttachmentVersions, "attachment version");
		MergeVersions(setup.m_aGarmentVersionConfigs, setup.m_GarmentVersions, "garment version");

		RK29_Versions.Stamp(setup);
		FillAttachmentLists(setup);
		FillGarmentLists(setup);
		BuildSlots(setup);
		return setup;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Merge(notnull RK29_KitSetup setup, array<ResourceName> sources, typename kind,
		string label)
	{
		if (!sources)
			return;

		foreach (ResourceName source : sources)
		{
			RK29_Catalog catalog = LoadCatalog(source, kind, label);
			if (catalog)
				catalog.MergeInto(setup, source);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Apart from Merge: one class serves three lists, and only the setup file says which.
	protected static void MergeVersions(array<ResourceName> sources, notnull RK29_Index<RK29_VersionFamily> into,
		string label)
	{
		if (!sources)
			return;

		foreach (ResourceName source : sources)
		{
			RK29_VersionCatalog catalog = RK29_VersionCatalog.Cast(LoadCatalog(source, RK29_VersionCatalog, label));
			if (catalog)
				into.AddAll(catalog.m_aFamilies);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A missing file and a file of another kind both leave nothing to read.
	protected static RK29_Catalog LoadCatalog(ResourceName source, typename kind, string label)
	{
		RK29_Catalog catalog = RK29_Catalog.Cast(LoadRoot(source));
		if (catalog && catalog.IsInherited(kind))
			return catalog;

		Print(string.Format("[RK29] %1 config missing/unreadable: %2", label, source), LogLevel.WARNING);
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! One row an attachment for all the sides that have it, in the order the catalog has the groups.
	protected static void FillAttachmentLists(notnull RK29_KitSetup setup)
	{
		map<string, ref array<string>> sidesOfGroup = new map<string, ref array<string>>();
		foreach (RK29_SideSetup side : setup.m_Sides.m_aAll)
		{
			if (!side.m_aAttachments)
				continue;

			array<string> groups = {};
			foreach (string id : side.m_aAttachments)
				setup.SpreadAttachments(id, groups);
			foreach (string groupId : groups)
			{
				array<string> having = sidesOfGroup.Get(groupId);
				if (!having)
				{
					having = {};
					sidesOfGroup.Set(groupId, having);
				}
				if (!having.Contains(side.m_sFactionKey))
					having.Insert(side.m_sFactionKey);
			}
		}

		foreach (RK29_AttachmentSet given : setup.m_AttachmentSets.m_aAll)
		{
			RK29_AttachmentGroup list = RK29_AttachmentGroup.Cast(setup.m_ChoiceGroups.Find(given.m_sList));
			array<string> factionKeys = sidesOfGroup.Get(given.m_sId);
			if (list && factionKeys && given.m_aAttachments)
				list.AddForSides(factionKeys, given.m_aAttachments);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void FillGarmentLists(notnull RK29_KitSetup setup)
	{
		foreach (RK29_ChoiceGroup g : setup.m_ChoiceGroups.m_aAll)
		{
			RK29_GarmentAttachmentGroup list = RK29_GarmentAttachmentGroup.Cast(g);
			if (!list)
				continue;

			foreach (RK29_SideSetup side : setup.m_Sides.m_aAll)
			{
				if (side.m_aClothes)
					list.AddFromSide(side.m_sFactionKey, side.m_aClothes);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void BuildSlots(notnull RK29_KitSetup setup)
	{
		foreach (RK29_SideKit sideKit : setup.m_Kits.m_aAll)
		{
			sideKit.BuildSpecialties();
			foreach (RK29_SideKit played : sideKit.AsPlayed())
			{
				RK29_KitComposition comp = played.Composition();
				if (comp)
					comp.BuildSlots(played);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Read once per session. Shared by everyone who asks, so nothing may write to one or
	//! to anything on it: a pass that needs to change something copies it first.
	static RK29_KitComposition LoadComposition(ResourceName res)
	{
		if (res == ResourceName.Empty)
			return null;

		RK29_KitComposition cached;
		if (s_mCompositions.Find(res, cached))
			return cached;

		Managed root = LoadRoot(res);
		if (!root)
		{
			Print(string.Format("[RK29] config ERROR - composition not found: %1",
				res), LogLevel.ERROR);
			return null;
		}
		RK29_KitComposition comp = RK29_KitComposition.Cast(root);
		if (!comp)
		{
			Print(string.Format("[RK29] config ERROR - not an RK29_KitComposition: %1",
				res), LogLevel.ERROR);
			return null;
		}

		s_mCompositions.Set(res, comp);
		return comp;
	}
}
