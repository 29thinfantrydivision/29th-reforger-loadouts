//------------------------------------------------------------------------------------------------
//! Role qualifications a composition grants. Each trait is one vanilla EEditableEntityLabel; the
//! speed bonus is whatever the base game does with that label - we grant it, we set no multipliers.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
enum RK29_ETrait
{
	NONE,			//!< nothing - a fresh row reads as unset rather than as a medic
	MEDIC,			//!< field dressing 1.5x, tourniquet 1.2x, casualty inspect/load/heal at a station 2x
	SAPPER,			//!< building 2x, deploying multi-part fortifications 2x, vehicle repair 2x
	VEHICLE_CREW	//!< vehicle repair, refuel, rearm and supply unloading 2x
}

//------------------------------------------------------------------------------------------------
class RK29_Traits
{
	//! MEDIC and SAPPER are the icons EditableEntityCore.conf puts on the labels those traits grant;
	//! the crew label has none, so it takes the nearest picture on the same sheet.
	protected static const ResourceName MEDIC_ICON
		= "{00AEC968FDD1DBD0}UI/Textures/Editor/ContentBrowser/ContentBrowser_Character_Medic.edds";
	protected static const ResourceName SAPPER_ICON
		= "{A707BB4A14979472}UI/Textures/Editor/ContentBrowser/ContentBrowser_Trait_Explosive.edds";
	protected static const ResourceName VEHICLE_CREW_ICON
		= "{48C179C2D6F9A236}UI/Textures/Editor/ContentBrowser/ContentBrowser_Trait_Management_Vehicle.edds";

	//------------------------------------------------------------------------------------------------
	static EEditableEntityLabel LabelOf(RK29_ETrait trait)
	{
		switch (trait)
		{
			case RK29_ETrait.MEDIC:			return EEditableEntityLabel.ROLE_MEDIC;
			case RK29_ETrait.SAPPER:		return EEditableEntityLabel.ROLE_SAPPER;
			case RK29_ETrait.VEHICLE_CREW:	return EEditableEntityLabel.TRAIT_VEHICLE_CREW;
		}
		return EEditableEntityLabel.NONE;
	}

	//------------------------------------------------------------------------------------------------
	static string NameOf(RK29_ETrait trait)
	{
		return typename.EnumToString(RK29_ETrait, trait);
	}

	//------------------------------------------------------------------------------------------------
	//! The name players read.
	static string TitleOf(RK29_ETrait trait)
	{
		switch (trait)
		{
			case RK29_ETrait.MEDIC:			return "Combat Medic";
			case RK29_ETrait.SAPPER:		return "Sapper";
			case RK29_ETrait.VEHICLE_CREW:	return "Vehicle Crew";
		}

		return NameOf(trait);
	}

	//------------------------------------------------------------------------------------------------
	//! What a trait does, read off the vanilla user actions that ask for the label
	//! LabelOf grants:
	//! - MEDIC (ROLE_MEDIC): SCR_InspectCasualtyUserAction:137,
	//!   SCR_LoadCasualtySupportStationUserAction:86, SCR_HealSupportStationAction:153; the dressing
	//!   and tourniquet multipliers are SCR_ConsumableEffectBase:141.
	//! - SAPPER (ROLE_SAPPER): SCR_CampaignBuildingBuildUserAction:74,
	//!   SCR_DeployMultiPartInventoryItemAction:384, SCR_RepairAtSupportStationAction:248.
	//! - VEHICLE_CREW (TRAIT_VEHICLE_CREW): repair:248, refuel:225, resupply:100,
	//!   SCR_ResourceContainerVehicleUnloadAction:178 - the same four TRAIT_HELI_CREW is read in.
	static string DescriptionOf(RK29_ETrait trait)
	{
		switch (trait)
		{
			case RK29_ETrait.MEDIC:
				return "Field dressing 1.5x faster, tourniquets 1.2x. Inspects, loads and heals"
					+ " casualties at medical stations 2x faster.";

			case RK29_ETrait.SAPPER:
				return "Builds and fortifies 2x faster. Repairs vehicles 2x faster.";

			case RK29_ETrait.VEHICLE_CREW:
				return "Repairs, refuels, rearms and unloads supplies 2x faster at vehicles.";
		}

		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Empty for a trait with no picture.
	static ResourceName IconOf(RK29_ETrait trait)
	{
		switch (trait)
		{
			case RK29_ETrait.MEDIC:			return MEDIC_ICON;
			case RK29_ETrait.SAPPER:		return SAPPER_ICON;
			case RK29_ETrait.VEHICLE_CREW:	return VEHICLE_CREW_ICON;
		}

		return ResourceName.Empty;
	}
}
