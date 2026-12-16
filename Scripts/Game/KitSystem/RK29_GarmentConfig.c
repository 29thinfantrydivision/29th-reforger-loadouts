//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_GarmentDef : RK29_GearDef
{
	[Attribute(desc: "Id garment rows refer to", category: "29th")]
	string m_sId;

	[Attribute(desc: "The garment prefab", params: "et", category: "29th")]
	ResourceName m_sPrefab;

	[Attribute(desc: "Picker label override. Wins over the prefab's in-game display name and over a row's own label. Empty = the in-game display name", category: "29th")]
	string m_sDisplayName;

	//------------------------------------------------------------------------------------------------
	override string GearId()
	{
		return m_sId;
	}

	//------------------------------------------------------------------------------------------------
	override string GearKind()
	{
		return "garment";
	}

	//------------------------------------------------------------------------------------------------
	override RK29_GearDef FindOfKind(notnull RK29_KitSetup setup, string id)
	{
		return setup.FindGarmentDef(id);
	}

	//------------------------------------------------------------------------------------------------
	override string AuthoredName()
	{
		return m_sDisplayName;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_GarmentCatalog
{
	[Attribute(desc: "Garment definitions", category: "29th")]
	ref array<ref RK29_GarmentDef> m_aGarments;
}
