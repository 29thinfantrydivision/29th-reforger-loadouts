//------------------------------------------------------------------------------------------------
//! Attachment catalog - Configs/KitSystem/Catalogs/RK29_Attachments.conf. The attachments, and the
//! groups they are handed out in. A side has the groups its roster names, one by one or by a shared
//! list; which gun takes one is read from the prefabs, never authored.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_AttachmentDef : RK29_GearDef
{
	[Attribute(desc: "Id attachment groups refer to. A rule in RK29_FitRules.conf may keep this attachment off some guns", category: "29th")]
	string m_sId;

	[Attribute(desc: "The attachment prefab", params: "et", category: "29th")]
	ResourceName m_sPrefab;

	[Attribute(desc: "Picker label override. Empty = the prefab's in-game display name", category: "29th")]
	string m_sDisplayName;

	[Attribute("0", desc: "This optic magnifies - drives the picker's magnified badge and the HUD magnified tally. Whether an OFFER of it counts is the attachment list's m_bMagnifiedExempt, not a property of the glass", category: "29th")]
	bool m_bMagnified;

	//------------------------------------------------------------------------------------------------
	override string Id()
	{
		return m_sId;
	}

	//------------------------------------------------------------------------------------------------
	override string GearKind()
	{
		return "attachment";
	}

	//------------------------------------------------------------------------------------------------
	override ResourceName Prefab()
	{
		return m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	override string AuthoredName()
	{
		return m_sDisplayName;
	}

	//------------------------------------------------------------------------------------------------
	override void CollectTags(RK29_ResolvedGroup g, notnull array<string> outTags)
	{
		super.CollectTags(g, outTags);
		if (m_bMagnified && (!g || !g.m_bMagnifiedExempt))
			outTags.Insert(RK29_KitTags.MAGNIFIED);
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_AttachmentSet
{
	[Attribute(desc: "Name the rosters call this group by in m_aAttachments, e.g. russian_rail_scopes. The rules in RK29_FitRules.conf call it group.russian_rail_scopes", category: "29th")]
	string m_sId;

	[Attribute(desc: "Attachment list of RK29_Choices.conf these go into, e.g. optics", category: "29th")]
	string m_sList;

	[Attribute(desc: "Its attachments, ids from m_aAttachments below. Every gun is offered the ones that fit it. 1x sights and magnified sights go in groups of their own", category: "29th")]
	ref array<string> m_aAttachments;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sId;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_AttachmentSetList
{
	[Attribute(desc: "Name a roster takes the whole list by in m_aAttachments, e.g. common", category: "29th")]
	string m_sId;

	[Attribute(desc: "Attachment groups that are the same on every side. A side without a gun they fit sees nothing of them", category: "29th")]
	ref array<string> m_aGroups;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sId;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_AttachmentCatalog : RK29_Catalog
{
	[Attribute(desc: "Lists of attachment groups a roster takes by one name", category: "29th")]
	ref array<ref RK29_AttachmentSetList> m_aSharedLists;

	[Attribute(desc: "Attachment groups, which the rosters hand out by name. The order here is the order of the rows where the menu does not sort them", category: "29th")]
	ref array<ref RK29_AttachmentSet> m_aAttachmentGroups;

	[Attribute(desc: "Every attachment the groups above name", category: "29th")]
	ref array<ref RK29_AttachmentDef> m_aAttachments;

	//------------------------------------------------------------------------------------------------
	override void MergeInto(notnull RK29_KitSetup setup, ResourceName source)
	{
		setup.m_AttachmentSetLists.AddAll(m_aSharedLists);
		setup.m_AttachmentSets.AddAll(m_aAttachmentGroups);
		setup.m_Attachments.AddAll(m_aAttachments);
	}
}
