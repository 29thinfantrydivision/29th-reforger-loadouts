//------------------------------------------------------------------------------------------------
//! What kind of thing a carried item is - Configs/KitSystem/Catalogs/RK29_ItemTypes.conf. The one
//! place that says where it goes and what gives way when a kit does not fit.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_ItemType
{
	[Attribute(desc: "Name an item, a gun or a row gives as its type, e.g. medical", category: "29th")]
	string m_sId;

	[Attribute("50", desc: "What gives way when the kit does not fit: an item only ever pushes out something with a HIGHER number, never an equal one. Types may share a number - pistol and rifle magazines do, so neither costs the other its place", category: "29th")]
	int m_iKeepRank;

	[Attribute(desc: "Where it goes, best first: uniform, trouser, rig, pack, or part of a container's name. A container left off is still used, once everything listed is full", category: "29th")]
	ref array<string> m_aPreferredContainers;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sId;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_ItemTypeCatalog : RK29_Catalog
{
	[Attribute(desc: "Item types", category: "29th")]
	ref array<ref RK29_ItemType> m_aItemTypes;

	//------------------------------------------------------------------------------------------------
	override void MergeInto(notnull RK29_KitSetup setup, ResourceName source)
	{
		setup.m_ItemTypes.AddAll(m_aItemTypes);
	}
}
