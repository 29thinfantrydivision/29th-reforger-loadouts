//------------------------------------------------------------------------------------------------
//! The ammunition icons on a magazine row, the ones vanilla's inventory draws on the same magazine.
//------------------------------------------------------------------------------------------------
class RK29_AmmoGlyphs
{
	protected static const ResourceName ICON_LAYOUT = "{AB29C0FFEEB21C00}UI/KitSystem/RK29_TraitIcon.layout";
	protected static const ResourceName IMAGESET
		= "{A37CF52DBA874559}UI/Imagesets/WeaponInfo/WeaponInfo_Ammo.imageset";
	protected static const float ICON_SIZE = 20.0;

	//! How many flags QuadOf has a picture for.
	protected static const int TYPE_BITS = 13;

	protected static ref map<ResourceName, int> s_mFlags = new map<ResourceName, int>();

	//------------------------------------------------------------------------------------------------
	static void ClearCaches()
	{
		s_mFlags.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla's EAmmoType flags for a magazine, 0 for anything else. One that states none is ball.
	static int FlagsOf(ResourceName prefab)
	{
		if (prefab == ResourceName.Empty)
			return 0;

		int flags;
		if (s_mFlags.Find(prefab, flags))
			return flags;

		flags = ReadFlags(prefab);
		s_mFlags.Set(prefab, flags);
		return flags;
	}

	//------------------------------------------------------------------------------------------------
	protected static int ReadFlags(ResourceName prefab)
	{
		Resource res = Resource.Load(prefab);
		if (!res.IsValid())
			return 0;

		IEntitySource src = res.GetResource().ToEntitySource();
		if (!src)
			return 0;

		// A magazine component without UIInfo does not end the search: another one may carry it.
		bool sawMagazine;
		for (int i = 0, n = src.GetComponentCount(); i < n; i++)
		{
			IEntityComponentSource comp = src.GetComponent(i);
			if (!comp || !RK29_MagazineFacts.IsMagazineClass(comp.GetClassName()))
				continue;

			sawMagazine = true;
			BaseContainer info = comp.GetObject("UIInfo");
			if (!info)
				continue;

			int flags;
			if (!info.Get("m_eAmmoTypeFlags", flags))
				return EAmmoType.FMJ;

			return flags;
		}

		if (sawMagazine)
			return EAmmoType.FMJ;

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	//! TraitIcons is authored on RK29_CountRow.layout and RK29_RunRow.layout.
	static void Stamp(notnull Widget row, int flags)
	{
		Widget box = row.FindAnyWidget("TraitIcons");
		if (!box)
			return;

		RK29_WidgetUtil.ClearChildren(box);

		for (int bit = 0; bit < TYPE_BITS; bit++)
		{
			int flag = 1 << bit;
			if (!(flags & flag))
				continue;

			string quad = QuadOf(flag);
			if (quad == "")
				continue;

			// from a layout: an ImageWidget made in script draws a corner of the sheet on black
			ImageWidget icon = ImageWidget.Cast(GetGame().GetWorkspace().CreateWidgets(ICON_LAYOUT, box));
			if (!icon)
				continue;

			// the size after the picture, as SCR_VisualisedBallisticConfig.ShowAmmoType does
			icon.LoadImageFromSet(0, IMAGESET, quad);
			icon.SetSize(ICON_SIZE, ICON_SIZE);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Spelled out: the imageset's casing follows no rule, and "ammotype-flare" is not the one in use.
	protected static string QuadOf(int flag)
	{
		switch (flag)
		{
			case EAmmoType.FMJ:					return "ammotype-fmj";
			case EAmmoType.TRACER:				return "ammotype-tracer";
			case EAmmoType.AP:					return "ammotype-AP";
			case EAmmoType.HE:					return "ammotype-HE";
			case EAmmoType.HEAT:				return "ammotype-HEAT";
			case EAmmoType.FRAG:				return "ammotype-frag";
			case EAmmoType.SMOKE:				return "ammotype-smoke";
			case EAmmoType.INCENDIARY:			return "ammotype-incendiary";
			case EAmmoType.SNIPER:				return "ammotype-sniper";
			case EAmmoType.ILLUMINATION:		return "ammotype-flare_1";
			case EAmmoType.TRAINING:			return "ammotype-training";
			case EAmmoType.SUBSONIC:			return "ammotype-subsonic";
			case EAmmoType.HEDP:				return "ammotype-HEDP";
		}
		return "";
	}
}
