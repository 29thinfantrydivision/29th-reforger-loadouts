//------------------------------------------------------------------------------------------------
class RK29_AmmoStartTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		int count = 0;
		source.Get("m_iCount", count);
		title = count.ToString() + " of ";

		array<string> types = {};
		if (source.Get("m_aTypes", types) && types)
			title += SCR_StringHelper.Join(", else ", types);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_AmmoStartTitle()]
class RK29_AmmoStart
{
	[Attribute("0", desc: "How many the kit starts with from this line", category: "29th")]
	int m_iCount;

	[Attribute(desc: "Ammunition types, best first: the line takes the first one the gun has on this kit", category: "29th")]
	ref array<string> m_aTypes;
}

//------------------------------------------------------------------------------------------------
class RK29_AmmoCellTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		int most = 0;
		int fewest = 0;
		title = "";
		source.Get("m_sLoad", title);
		if (title == "")
			title = RK29_AmmoLoad.NORMAL;
		source.Get("m_iMax", most);
		source.Get("m_iMin", fewest);
		title = string.Format("%1 - max %2, min %3", title, most, fewest);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_AmmoCellTitle()]
class RK29_AmmoCell
{
	[Attribute("normal", desc: "Load this cell is for, a name from m_aAmmoLoads", category: "29th")]
	string m_sLoad;

	[Attribute("0", desc: "Most the kit may carry. 0 = this load gets no ammunition for these guns", category: "29th")]
	int m_iMax;

	[Attribute("0", desc: "Fewest the kit may be issued with", category: "29th")]
	int m_iMin;

	[Attribute(desc: "What the kit starts with, line by line. The magazine in the gun is the first line's", category: "29th")]
	ref array<ref RK29_AmmoStart> m_aStart;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_AmmoRow
{
	[Attribute(desc: "Name a gun calls this row by in m_sAmmoRow, e.g. rifle", category: "29th")]
	string m_sId;

	[Attribute(desc: "One cell per load. A load with no cell here gets the normal one", category: "29th")]
	ref array<ref RK29_AmmoCell> m_aCells;

	//------------------------------------------------------------------------------------------------
	RK29_AmmoCell CellFor(string load)
	{
		if (!m_aCells)
			return null;

		RK29_AmmoCell normal;
		foreach (RK29_AmmoCell cell : m_aCells)
		{
			if (!cell)
				continue;
			if (cell.m_sLoad == load)
				return cell;
			if (cell.m_sLoad == RK29_AmmoLoad.NORMAL && !normal)
				normal = cell;
		}
		return normal;
	}

	//------------------------------------------------------------------------------------------------
	static string GroupIdOf(string rowId)
	{
		return rowId + "_ammo";
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_AmmoLoad
{
	static const string NORMAL = "normal";

	[Attribute(desc: "Name a role calls this load by in m_sAmmoLoad, e.g. heavy", category: "29th")]
	string m_sId;

	[Attribute(uiwidget: UIWidgets.ComboBox, desc: "Magazine sizes this load hands out where the gun has them. EMPTY = standard ones, or what the gun asks for", enums: ParamEnumArray.FromEnum(RK29_EMagSize), category: "29th")]
	ref array<RK29_EMagSize> m_aSizes;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_AmmoLoadCatalog
{
	[Attribute(desc: "The loads: how heavily a role is supplied", category: "29th")]
	ref array<ref RK29_AmmoLoad> m_aAmmoLoads;

	[Attribute(desc: "The amounts, a row per kind of gun", category: "29th")]
	ref array<ref RK29_AmmoRow> m_aAmmoRows;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sAmmoRow")]
class RK29_GunAmmo
{
	[Attribute(desc: "Row of RK29_AmmoLoads.conf that says how much of it a kit gets, e.g. 40mm_smoke", category: "29th")]
	string m_sAmmoRow;

	[Attribute(desc: "Named magazine set it comes from, e.g. 40mm_smoke. EMPTY = found by the gun's magazine well", category: "29th")]
	string m_sMagazineSet;

	//------------------------------------------------------------------------------------------------
	string GroupId()
	{
		return RK29_AmmoRow.GroupIdOf(m_sAmmoRow);
	}
}
