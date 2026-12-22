//------------------------------------------------------------------------------------------------
class RK29_AmmoCellTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		int most = 0;
		int fewest = 0;
		int loaded = 0;
		int extra = 0;
		title = "";
		source.Get("m_sLoad", title);
		if (title == "")
			title = RK29_AmmoCell.NORMAL;
		source.Get("m_iMax", most);
		source.Get("m_iMin", fewest);
		source.Get("m_iLoaded", loaded);
		source.Get("m_iExtra", extra);
		title = string.Format("%1 - starts %2 + %3, max %4, min %5", title, loaded, extra, most, fewest);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_AmmoCellTitle()]
class RK29_AmmoCell
{
	static const string NORMAL = "normal";

	[Attribute("normal", desc: "Load this cell is for, the name a role gives in m_sAmmoLoad", category: "29th")]
	string m_sLoad;

	[Attribute("0", desc: "Most the kit may carry. 0 = this load gets no ammunition for these guns", category: "29th")]
	int m_iMax;

	[Attribute("0", desc: "Fewest the kit may be issued with", category: "29th")]
	int m_iMin;

	[Attribute("0", desc: "How many of the loaded magazine the kit starts with, the one in the gun among them", category: "29th")]
	int m_iLoaded;

	[Attribute("0", desc: "How many of the extra magazine it starts with. Where the group has no extra one, that many more of the loaded one", category: "29th")]
	int m_iExtra;

	//------------------------------------------------------------------------------------------------
	int StartCount()
	{
		return m_iLoaded + m_iExtra;
	}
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
	string Id()
	{
		return m_sId;
	}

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
			if (cell.m_sLoad == RK29_AmmoCell.NORMAL && !normal)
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
[BaseContainerProps(configRoot: true)]
class RK29_AmmoLoadCatalog : RK29_Catalog
{
	[Attribute(desc: "The amounts, a row per kind of gun", category: "29th")]
	ref array<ref RK29_AmmoRow> m_aAmmoRows;

	//------------------------------------------------------------------------------------------------
	override void MergeInto(notnull RK29_KitSetup setup, ResourceName source)
	{
		setup.m_AmmoRows.AddAll(m_aAmmoRows);
	}
}
