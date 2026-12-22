//------------------------------------------------------------------------------------------------
//! How far a sight zooms, read out of its prefab.
//------------------------------------------------------------------------------------------------
class RK29_ZoomRange
{
	float m_fMin;
	float m_fMax;

	protected static ref map<ResourceName, ref RK29_ZoomRange> s_mZoomCache = new map<ResourceName, ref RK29_ZoomRange>();

	//------------------------------------------------------------------------------------------------
	//! An optic's zoom band off its own prefab source; 1 and 1 for anything that magnifies nothing.
	//! Never authored. One flat pass over the merged component list, never an ancestry walk.
	//! Rules, verified against the vanilla and RHS prefabs we field:
	//!  - `Enabled 0` is skipped, absent means enabled (the MBS carries a switched-off backup).
	//!  - a CollimatorSights component is a red dot: 1x, with no magnification to read.
	//!  - everything else contributes only if it has the sights fields, matching on what a component
	//!    carries rather than a class-name list (RHS ships RHS_2DSightsComponentV2).
	//!  - the greatest ceiling wins across components.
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

					// absent = enabled: only an authored zero switches a component off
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

		// only a real read is remembered: a prefab that would not load is not an answer of 1x, and
		// caching one would make the failure permanent for the session
		if (!read)
			return;

		RK29_ZoomRange range = new RK29_ZoomRange();
		range.m_fMin = bestMin;
		range.m_fMax = bestMax;
		s_mZoomCache.Set(prefab, range);
	}

	//------------------------------------------------------------------------------------------------
	//! One component's own zoom range, false when it is not a sight at all.
	//!
	//! m_fMagnification starts at 1 and is overwritten only on a successful Get: its class default
	//! is 10, so falling back to that would have every non-magnifying component claim 10x. A
	//! variable scope states its range in SightsFOVInfo (a fixed one authors base zoom alone - the
	//! TA648MDO states 6 and no maximum), and the VC18DSCO authors m_fMagnification 1 beside a
	//! zoomMax of 8 - which is why the ceiling is the greatest of the three, not the last read.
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
