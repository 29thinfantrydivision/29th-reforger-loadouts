//------------------------------------------------------------------------------------------------
//! Role qualifications a kit grants. Each is one vanilla EEditableEntityLabel; the speed bonus is whatever
//! the base game does with that label.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
enum RK29_ETrait
{
	NONE,
	MEDIC,
	SAPPER,
	VEHICLE_CREW
}

//------------------------------------------------------------------------------------------------
class RK29_Traits
{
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
	//! Read off the vanilla user actions that check ROLE_MEDIC, ROLE_SAPPER and TRAIT_VEHICLE_CREW, and for
	//! the dressing and tourniquet speeds off SCR_ConsumableEffectBase:141.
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
