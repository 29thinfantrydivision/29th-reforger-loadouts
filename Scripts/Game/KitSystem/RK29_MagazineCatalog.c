//------------------------------------------------------------------------------------------------
//! Magazine variant catalog - Configs/KitSystem/Catalogs/RK29_Magazines.conf. Named ammo variants
//! per magazine well; an ammo entry's variant resolves through the slot weapon's wells, so one
//! declaration covers every weapon sharing that well.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class RK29_MagVariant
{
	[Attribute(desc: "Variant name referenced by m_sVariant on a weapon ammo entry, e.g. tracer, ap", category: "29th")]
	string m_sName;

	[Attribute(desc: "Factions this magazine is for, e.g. RHS_USAF. EMPTY = every faction that states nothing of its own under this name and well. An exact match always wins, wherever it sits", category: "29th")]
	ref array<string> m_aFactionKeys;

	[Attribute(desc: "Magazine/ammo prefab", params: "et", category: "29th")]
	ResourceName m_sPrefab;
}

[BaseContainerProps(), BaseContainerCustomTitleField("m_sMagazineWell")]
class RK29_MagazineSet
{
	[Attribute(desc: "MagazineWell class name, e.g. MagazineWellStanag556, MagazineWellAK545", category: "29th")]
	string m_sMagazineWell;

	[Attribute(desc: "Colour of every magazine in this set, e.g. coyote. EMPTY = the plain set. A gun whose m_sMagazineColour names this colour takes a variant from here when the set has it, else from the plain set", category: "29th")]
	string m_sColour;

	[Attribute(desc: "Named variants", category: "29th")]
	ref array<ref RK29_MagVariant> m_aVariants;
}

[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class RK29_AmmoTags
{
	[Attribute(desc: "What the ammunition is called: a magazine variant's name (ap), or the name a gun gives its own round (pg7vl)", category: "29th")]
	string m_sName;

	[Attribute(desc: "What kind of ammunition that is, names from RK29_Tags.conf, e.g. heat. Every row carrying ammunition of this name has them, on any gun", category: "29th")]
	ref array<string> m_aTags;
}

[BaseContainerProps(configRoot: true)]
class RK29_MagazineSetCatalog
{
	[Attribute(desc: "Magazine variant sets, keyed by magazine well", category: "29th")]
	ref array<ref RK29_MagazineSet> m_aMagazineSets;

	[Attribute(desc: "Gear tags by ammunition name, written once for every gun that uses the name", category: "29th")]
	ref array<ref RK29_AmmoTags> m_aAmmoTags;
}
