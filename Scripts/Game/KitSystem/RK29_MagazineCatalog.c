//------------------------------------------------------------------------------------------------
//! Magazine catalog - Configs/KitSystem/Catalogs/RK29_Magazines.conf. The magazines, and the groups
//! they are handed out in. A side has the groups its roster names, one by one or by a shared list,
//! and a gun is offered the ones among them that fit it; how many a kit gets is RK29_AmmoLoads.conf's
//! to say.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
class RK29_MagazineTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		title = "";
		source.Get("m_sId", title);

		bool enabled = true;
		if (source.Get("m_bEnabled", enabled) && !enabled)
			title = "(parked) " + title;
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sColor")]
class RK29_MagazineColor
{
	[Attribute(desc: "Name of the color, e.g. tan. A gun whose m_sMagazineColor says the same is handed this one", category: "29th")]
	string m_sColor;

	[Attribute(desc: "The same magazine in this color", params: "et", category: "29th")]
	ResourceName m_sPrefab;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_MagazineTitle()]
class RK29_Magazine
{
	[Attribute(desc: "Name the magazine groups call it by, e.g. stanag_tracer. Saved kits store it, so changing it loses the picks made on it", category: "29th")]
	string m_sId;

	[Attribute(desc: "Its name in the menu, e.g. LPS ball. EMPTY = the magazine's own name", category: "29th")]
	string m_sDisplayName;

	[Attribute(desc: "Magazine/ammo prefab", params: "et", category: "29th")]
	ResourceName m_sPrefab;

	[Attribute(desc: "What kind of item this is, a name from RK29_ItemTypes.conf - it decides where the magazine goes and what gives way when the kit does not fit. Required", category: "29th")]
	string m_sType;

	[Attribute("1", desc: "How many it counts for against the kit's allowance, e.g. 2 for a 71 round drum", category: "29th")]
	int m_iCountsAs;

	[Attribute(desc: "Gear tags it has, names from RK29_Tags.conf, e.g. ap", category: "29th")]
	ref array<string> m_aTags;

	[Attribute(desc: "The same magazine in other colors, for the guns that ask for one in m_sMagazineColor. A color missing here leaves such a gun with the magazine above", category: "29th")]
	ref array<ref RK29_MagazineColor> m_aColors;

	[Attribute("1", desc: "Clear it to park this magazine: it stays written here and is never offered", category: "29th")]
	bool m_bEnabled;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sId;
	}

	//------------------------------------------------------------------------------------------------
	bool IsOffered()
	{
		return m_bEnabled && m_sPrefab != ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	ResourceName PrefabIn(string color)
	{
		if (color == "" || !m_aColors)
			return m_sPrefab;
		foreach (RK29_MagazineColor other : m_aColors)
		{
			if (other && other.m_sColor == color && other.m_sPrefab != ResourceName.Empty)
				return other.m_sPrefab;
		}
		return m_sPrefab;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_MagazineGroup
{
	[Attribute(desc: "Name the rosters call this group by in m_aMagazines, e.g. ak545_plastic", category: "29th")]
	string m_sId;

	[Attribute("Magazines", desc: "What the menu calls a gun's list of these, e.g. Belts, Shells", category: "29th")]
	string m_sDisplayName;

	[Attribute(desc: "Its magazines, ids from m_aMagazines below, in the order the menu shows them. All of them have to fit the same guns", category: "29th")]
	ref array<string> m_aMagazines;

	[Attribute(desc: "The one that starts in the gun, which most of the starting magazines are. EMPTY = the first. While a tag keeps it away, the first one left", category: "29th")]
	string m_sLoaded;

	[Attribute(desc: "The one a kit carries a few of beside those, e.g. stanag_tracer. EMPTY = none, and the kit gets that many more of the loaded one", category: "29th")]
	string m_sExtra;

	[Attribute(desc: "Row of RK29_AmmoLoads.conf these are counted by, for a list of its own beside the gun's magazines, e.g. 40mm_smoke. EMPTY = the gun's own row", category: "29th")]
	string m_sAmmoRow;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sId;
	}

	//------------------------------------------------------------------------------------------------
	string RowFor(notnull RK29_WeaponDef gun)
	{
		if (m_sAmmoRow != "")
			return m_sAmmoRow;
		return gun.m_sAmmoRow;
	}

	//------------------------------------------------------------------------------------------------
	bool Fits(notnull RK29_KitSetup setup, ResourceName weapon)
	{
		if (!m_aMagazines)
			return false;

		foreach (string id : m_aMagazines)
		{
			RK29_Magazine magazine = setup.m_Magazines.Find(id);
			if (magazine && magazine.IsOffered() && RK29_MagazineFacts.Accepts(weapon, magazine.m_sPrefab))
				return true;
		}
		return false;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_MagazineList
{
	[Attribute(desc: "Name a roster takes the whole list by in m_aMagazines, e.g. common", category: "29th")]
	string m_sId;

	[Attribute(desc: "Magazine groups that are the same on every side. A side without the gun sees nothing of them. A group a side has its own version of does not belong here", category: "29th")]
	ref array<string> m_aGroups;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sId;
	}
}

//------------------------------------------------------------------------------------------------
enum RK29_EMagazineChange
{
	REPLACE,
	APPEND
}

//------------------------------------------------------------------------------------------------
class RK29_RoleMagazinesTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		string role = "";
		source.Get("m_sRole", role);
		string gun = "";
		source.Get("m_sGun", gun);
		string group = "";
		source.Get("m_sGroup", group);
		int change = RK29_EMagazineChange.REPLACE;
		source.Get("m_eChange", change);

		if (change == RK29_EMagazineChange.APPEND)
			title = RK29_RoleMagazines.Who(role, gun) + ": append " + group;
		else
			title = RK29_RoleMagazines.Who(role, gun) + ": replace with " + group;
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_RoleMagazinesTitle()]
class RK29_RoleMagazines
{
	[Attribute(desc: "Role this is for, an m_sRole, e.g. sniper. EMPTY = every role, for the gun below", category: "29th")]
	string m_sRole;

	[Attribute(desc: "Gun this is for: a gun id, e.g. m38, which covers its versions, or a gun type or tag (tag.shotgun) or a gun list of RK29_FitRules.conf (list.front_sight_post), which reach every gun of that kind. EMPTY = every gun of the role. Where several entries reach one gun, only the one that names it most closely counts, and between two alike the one with a role", category: "29th")]
	string m_sGun;

	[Attribute("0", uiwidget: UIWidgets.ComboBox, desc: "REPLACE = they get the group below and not this side's normal one. APPEND = they get both, the normal one first. Several entries for the same role and gun have the same on all of them", enums: ParamEnumArray.FromEnum(RK29_EMagazineChange), category: "29th")]
	RK29_EMagazineChange m_eChange;

	[Attribute(desc: "Magazine group they get, an id from RK29_Magazines.conf, e.g. m14_match", category: "29th")]
	string m_sGroup;

	//------------------------------------------------------------------------------------------------
	string Describe()
	{
		return Who(m_sRole, m_sGun);
	}

	//------------------------------------------------------------------------------------------------
	static string Who(string role, string gun)
	{
		if (role == "" && gun == "")
			return "nobody";
		if (gun == "")
			return role;
		if (role == "")
			return "every " + gun;
		return role + " " + gun;
	}

	//------------------------------------------------------------------------------------------------
	int Closeness(notnull RK29_KitSetup setup, string role, string gun)
	{
		if (m_sRole != "" && m_sRole != role)
			return 0;

		int closeness;
		if (m_sGun != "")
		{
			RK29_GunNames names = setup.GunNames(gun);
			if (names)
				closeness = names.Closeness(m_sGun);
			if (closeness == 0)
				return 0;
		}

		closeness *= 2;
		if (m_sRole != "")
			closeness++;
		return closeness;
	}
}

//------------------------------------------------------------------------------------------------
//! One line of a roster's m_aMagazines.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sGroup")]
class RK29_SideMagazines
{
	[Attribute(desc: "Magazines this side has, the id of a group or of a shared list from RK29_Magazines.conf, e.g. ak545 or common", category: "29th")]
	string m_sGroup;

	[Attribute(desc: "Roles or guns that get another group in place of this one, or as well as it", category: "29th")]
	ref array<ref RK29_RoleMagazines> m_aRoleChanges;

	//------------------------------------------------------------------------------------------------
	void AddFor(notnull RK29_KitSetup setup, string role, string gun, notnull array<string> outIds)
	{
		array<RK29_RoleMagazines> deciding = {};
		CollectDeciding(setup, role, gun, deciding);
		if (!HasKind(deciding, RK29_EMagazineChange.REPLACE))
			outIds.Insert(m_sGroup);
		foreach (RK29_RoleMagazines change : deciding)
		{
			outIds.Insert(change.m_sGroup);
		}
	}

	//------------------------------------------------------------------------------------------------
	void CollectDeciding(notnull RK29_KitSetup setup, string role, string gun,
		notnull array<RK29_RoleMagazines> outChanges)
	{
		if (!m_aRoleChanges)
			return;

		int closest;
		foreach (RK29_RoleMagazines change : m_aRoleChanges)
		{
			if (!change || change.m_sGroup == "")
				continue;

			int closeness = change.Closeness(setup, role, gun);
			if (closeness == 0 || closeness < closest)
				continue;
			if (closeness > closest)
				outChanges.Clear();
			closest = closeness;
			outChanges.Insert(change);
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool HasKind(notnull array<RK29_RoleMagazines> changes, RK29_EMagazineChange kind)
	{
		foreach (RK29_RoleMagazines change : changes)
		{
			if (change.m_eChange == kind)
				return true;
		}
		return false;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_MagazineCatalog : RK29_Catalog
{
	[Attribute(desc: "Lists of magazine groups a roster takes by one name", category: "29th")]
	ref array<ref RK29_MagazineList> m_aSharedLists;

	[Attribute(desc: "Magazine groups, which the rosters hand out by name", category: "29th")]
	ref array<ref RK29_MagazineGroup> m_aMagazineGroups;

	[Attribute(desc: "Every magazine the groups above name", category: "29th")]
	ref array<ref RK29_Magazine> m_aMagazines;

	//------------------------------------------------------------------------------------------------
	override void MergeInto(notnull RK29_KitSetup setup, ResourceName source)
	{
		setup.m_MagazineLists.AddAll(m_aSharedLists);
		setup.m_MagazineGroups.AddAll(m_aMagazineGroups);
		setup.m_Magazines.AddAll(m_aMagazines);
	}
}
