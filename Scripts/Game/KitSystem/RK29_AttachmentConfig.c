//------------------------------------------------------------------------------------------------
//! Attachment catalog - Configs/KitSystem/Catalogs/*.conf. Attachments are defined once and
//! referenced by id; slot compatibility is read from the prefab, never authored.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_AttachmentDef
{
	[Attribute(desc: "Id attachment groups refer to", category: "29th")]
	string m_sId;

	[Attribute(desc: "The attachment prefab", params: "et", category: "29th")]
	ResourceName m_sPrefab;

	[Attribute(desc: "Picker label override. Empty = the prefab's in-game display name", category: "29th")]
	string m_sDisplayName;

	[Attribute(desc: "Id of the attachment this is another version of, e.g. a colour of it. The picker shows one row for all versions offered in a list, and the versions as a pick under the chosen one. EMPTY = not a version of anything", category: "29th")]
	string m_sVersionOf;

	[Attribute(desc: "This version's name in that pick, e.g. Tan. Empty = its usual picker label", category: "29th")]
	string m_sVersionName;

	[Attribute(desc: "Heading over the version pick, set on the one the others are versions of, e.g. Colour. Empty = Version", category: "29th")]
	string m_sVersionHeading;

	[Attribute("0", desc: "This optic magnifies - drives the picker's magnified badge and the HUD magnified tally. Whether an OFFER of it counts is the attachment group's m_bMagnifiedExempt, not a property of the glass", category: "29th")]
	bool m_bMagnified;

	[Attribute(desc: "What kind of gear this is, names from RK29_Tags.conf, e.g. bayonet - a script can take tagged gear away from a side and a role. A magnified sight has magnified_sight already, where the magnified tally counts it", category: "29th")]
	ref array<string> m_aTags;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_AttachmentCatalog
{
	[Attribute(desc: "Attachment definitions", category: "29th")]
	ref array<ref RK29_AttachmentDef> m_aAttachments;
}
