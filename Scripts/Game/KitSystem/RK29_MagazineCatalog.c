//------------------------------------------------------------------------------------------------
//! Magazine catalog - Configs/KitSystem/Catalogs/RK29_Magazines.conf. The magazines each well or
//! named set holds, each saying what kind of ammunition it is, its size and what it counts for. A
//! gun finds its magazines by its wells unless it names a set of its own; how many a kit hands out
//! is RK29_AmmoLoads.conf's to say.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
enum RK29_EMagSize
{
	STANDARD,
	LARGE
}

//------------------------------------------------------------------------------------------------
class RK29_MagazineTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		title = "";
		source.Get("m_sId", title);
		if (title == "")
			source.Get("m_sType", title);

		RK29_EMagSize size = RK29_EMagSize.STANDARD;
		if (source.Get("m_eSize", size) && size == RK29_EMagSize.LARGE)
			title += ", large";

		array<string> sides = {};
		if (source.Get("m_aFactionKeys", sides) && sides && !sides.IsEmpty())
			title += " (" + SCR_StringHelper.Join(", ", sides) + ")";

		bool enabled = true;
		if (source.Get("m_bEnabled", enabled) && !enabled)
			title = "(parked) " + title;
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sColour")]
class RK29_MagazineColour
{
	[Attribute(desc: "Name of the colour, e.g. tan. A gun whose m_sMagazineColour says the same is handed this one", category: "29th")]
	string m_sColour;

	[Attribute(desc: "The same magazine in this colour", params: "et", category: "29th")]
	ResourceName m_sPrefab;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_MagazineTitle()]
class RK29_Magazine
{
	[Attribute(desc: "What kind of ammunition it holds, a name from this file's ammunition types, e.g. ball, tracer", category: "29th")]
	string m_sType;

	[Attribute("0", uiwidget: UIWidgets.ComboBox, desc: "How big it is among the magazines of this set. A large one only shows on a gun or in a load that asks for large", enums: ParamEnumArray.FromEnum(RK29_EMagSize), category: "29th")]
	RK29_EMagSize m_eSize;

	[Attribute("1", desc: "How many it counts for against the kit's allowance, e.g. 2 for a 71 round drum", category: "29th")]
	int m_iCountsAs;

	[Attribute(desc: "Its name in the menu where the type's own is not enough, e.g. LPS ball. EMPTY = the type's name, else the magazine's own", category: "29th")]
	string m_sDisplayName;

	[Attribute(desc: "Sides this magazine is for, e.g. RHS_USAF. EMPTY = every side that has none of its own of the same type and size: one written for a side replaces it there", category: "29th")]
	ref array<string> m_aFactionKeys;

	[Attribute(desc: "Magazine/ammo prefab", params: "et", category: "29th")]
	ResourceName m_sPrefab;

	[Attribute(desc: "The same magazine in other colours, for the guns that ask for one in m_sMagazineColour. A colour missing here leaves such a gun with the magazine above", category: "29th")]
	ref array<ref RK29_MagazineColour> m_aColours;

	[Attribute(desc: "Only for a set holding two magazines of the same type and size: the name that tells this one apart in saved kits. EMPTY = the type, with large_ before it for a large one", category: "29th")]
	string m_sId;

	[Attribute("1", desc: "Clear it to park this magazine: it stays written here and is never offered", category: "29th")]
	bool m_bEnabled;

	//------------------------------------------------------------------------------------------------
	string EntryId()
	{
		if (m_sId != "")
			return m_sId;
		if (m_eSize == RK29_EMagSize.LARGE)
			return "large_" + m_sType;
		return m_sType;
	}

	//------------------------------------------------------------------------------------------------
	ResourceName PrefabIn(string colour)
	{
		if (colour == "" || !m_aColours)
			return m_sPrefab;
		foreach (RK29_MagazineColour other : m_aColours)
		{
			if (other && other.m_sColour == colour && other.m_sPrefab != ResourceName.Empty)
				return other.m_sPrefab;
		}
		return m_sPrefab;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseContainerCustomTitleFields({"m_sId", "m_sMagazineWell"}, "%1 %2")]
class RK29_MagazineSet
{
	[Attribute(desc: "Name of this set, for a gun that names it in m_sMagazineSet, e.g. rpg7. EMPTY = found by the magazine well", category: "29th")]
	string m_sId;

	[Attribute(desc: "MagazineWell class name, e.g. MagazineWellStanag556: every gun with that well takes this set. EMPTY on a named set", category: "29th")]
	string m_sMagazineWell;

	[Attribute("Magazines", desc: "What the menu calls a gun's list of these, e.g. Belts, Shells", category: "29th")]
	string m_sDisplayName;

	[Attribute(desc: "What kind of item these are, a name from RK29_ItemTypes.conf. EMPTY = the gun's m_sAmmoType", category: "29th")]
	string m_sItemType;

	[Attribute(desc: "The magazines, in the order the menu shows them", category: "29th")]
	ref array<ref RK29_Magazine> m_aMagazines;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_AmmoType
{
	[Attribute(desc: "Name magazines and start lines call this kind of ammunition by, e.g. ap", category: "29th")]
	string m_sId;

	[Attribute(desc: "What the menu calls it, e.g. Battle mix. EMPTY = the magazine's own name", category: "29th")]
	string m_sDisplayName;

	[Attribute(desc: "Gear tags every magazine of this type has, names from RK29_Tags.conf, e.g. heat", category: "29th")]
	ref array<string> m_aTags;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_MagazineSetCatalog
{
	[Attribute(desc: "Magazine sets, found by magazine well or by name", category: "29th")]
	ref array<ref RK29_MagazineSet> m_aMagazineSets;

	[Attribute(desc: "Every kind of ammunition the magazines above can hold", category: "29th")]
	ref array<ref RK29_AmmoType> m_aAmmoTypes;
}
