//------------------------------------------------------------------------------------------------
//! How far a sight zooms, read out of its prefab.
//------------------------------------------------------------------------------------------------
class RK29_ZoomRange
{
	float m_fMin;
	float m_fMax;

	protected static ref map<ResourceName, ref RK29_ZoomRange> s_mZoomCache = new map<ResourceName, ref RK29_ZoomRange>();

	//------------------------------------------------------------------------------------------------
	//! 1 and 1 for what does not magnify. The highest zoom among the enabled components wins. A sight is
	//! known by its fields, not its class name: RHS ships RHS_2DSightsComponentV2.
	static void ReadZoomRange(ResourceName prefab, out float minZoom, out float maxZoom)
	{
		minZoom = 1;
		maxZoom = 1;
		if (prefab == ResourceName.Empty)
			return;

		RK29_ZoomRange cached = s_mZoomCache.Get(prefab);
		if (cached)
		{
			minZoom = cached.m_fMin;
			maxZoom = cached.m_fMax;
			return;
		}

		float bestMin = 1;
		float bestMax = 1;
		bool found = false;
		bool read = false;

		Resource res = Resource.Load(prefab);
		if (res.IsValid())
		{
			IEntitySource src = res.GetResource().ToEntitySource();
			if (src)
			{
				read = true;
				for (int i = 0, n = src.GetComponentCount(); i < n; i++)
				{
					IEntityComponentSource comp = src.GetComponent(i);
					if (!comp)
						continue;

					bool enabled = true;
					comp.Get("Enabled", enabled);
					if (!enabled)
						continue;

					float compMin;
					float compMax;
					if (!ComponentZoom(comp, compMin, compMax))
						continue;

					if (found && compMax <= bestMax)
						continue;

					found = true;
					bestMin = compMin;
					bestMax = compMax;
				}
			}
		}

		minZoom = bestMin;
		maxZoom = bestMax;

		// a prefab that would not load is not an answer of 1x, so it is not remembered
		if (!read)
			return;

		RK29_ZoomRange range = new RK29_ZoomRange();
		range.m_fMin = bestMin;
		range.m_fMax = bestMax;
		s_mZoomCache.Set(prefab, range);
	}

	//------------------------------------------------------------------------------------------------
	//! False when it is not a sight. Magnification starts at 1, not at its class default of 10, which every
	//! component without it would then claim. The top is the greatest of the three values: the VC18DSCO
	//! states magnification 1 beside a zoom maximum of 8.
	protected static bool ComponentZoom(notnull IEntityComponentSource comp, out float compMin, out float compMax)
	{
		compMin = 1;
		compMax = 1;

		if (comp.GetClassName().Contains("CollimatorSights"))
			return true;

		float mag = 1.0;
		bool sights = comp.Get("m_fMagnification", mag);

		float baseZoom = 0;
		float zoomMax = 0;
		BaseContainer fov = comp.GetObject("SightsFOVInfo");
		if (fov)
		{
			if (fov.Get("m_fBaseZoom", baseZoom))
				sights = true;
			if (fov.Get("m_fZoomMax", zoomMax))
				sights = true;
		}

		if (!sights)
			return false;

		compMin = mag;
		if (baseZoom > 0)
			compMin = baseZoom;
		compMax = Math.Max(compMin, Math.Max(zoomMax, mag));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	static void ClearCaches()
	{
		s_mZoomCache.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! "4x", "2.7x", "3x-9x". The tolerance keeps ends that round to the same tenth from reading as a range.
	static string TextOf(ResourceName optic)
	{
		float minZoom;
		float maxZoom;
		ReadZoomRange(optic, minZoom, maxZoom);

		string text = NumberText(minZoom) + "x";
		if (maxZoom - minZoom > 0.05)
			text += "-" + NumberText(maxZoom) + "x";
		return text;
	}

	//------------------------------------------------------------------------------------------------
	protected static string NumberText(float zoom)
	{
		string text = zoom.ToString(-1, 1);
		if (text.EndsWith(".0"))
			text = text.Substring(0, text.Length() - 2);
		return text;
	}
}
