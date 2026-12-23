//------------------------------------------------------------------------------------------------
//! Unit badges a gun can be marked with in the picker (RK29_EntryWeapon.m_eBadge). A badge moves the gun down
//! its list and stops nobody from taking it.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! A new member needs a case in NameOf and in IconOf; without an icon its badge never shows.
enum RK29_EBadge
{
	NONE,
	SHARPSHOOTER_RIFLE
}

//------------------------------------------------------------------------------------------------
class RK29_Badges
{
	protected static const ResourceName SHARPSHOOTER_RIFLE_ICON
		= "{AB29C0FFEE2B4D01}UI/Textures/KitSystem/29th_Badge_Sharpshooter_Rifle.edds";

	//------------------------------------------------------------------------------------------------
	static string NameOf(RK29_EBadge badge)
	{
		switch (badge)
		{
			case RK29_EBadge.NONE:					return "None";
			case RK29_EBadge.SHARPSHOOTER_RIFLE:	return "Sharpshooter Badge: Rifle";
		}

		return typename.EnumToString(RK29_EBadge, badge);
	}

	//------------------------------------------------------------------------------------------------
	static ParamEnumArray ParamEnums()
	{
		ParamEnumArray params = new ParamEnumArray();

		array<int> values = {};
		SCR_Enum.GetEnumValues(RK29_EBadge, values);
		foreach (int value : values)
		{
			params.Insert(new ParamEnum(NameOf(value), value.ToString()));
		}

		return params;
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName IconOf(RK29_EBadge badge)
	{
		switch (badge)
		{
			case RK29_EBadge.SHARPSHOOTER_RIFLE:	return SHARPSHOOTER_RIFLE_ICON;
		}

		return ResourceName.Empty;
	}
}