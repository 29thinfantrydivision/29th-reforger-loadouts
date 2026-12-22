//------------------------------------------------------------------------------------------------
//! What a gun or an attachment prefab says about itself: wells, seats, what is on it, what it mounts. Do not
//! move the repeated prefab load into a helper that returns the source: the Resource keeps the prefab alive,
//! so the source would point at freed memory and read as declaring nothing.
//------------------------------------------------------------------------------------------------
class RK29_GunFacts
{
	protected static ref map<ResourceName, ResourceName> s_mDefaultMagCache = new map<ResourceName, ResourceName>();
	protected static ref map<ResourceName, ref array<string>> s_mWellsCache = new map<ResourceName, ref array<string>>();
	protected static ref map<ResourceName, ref array<string>> s_mSeatedWellsCache = new map<ResourceName, ref array<string>>();
	protected static ref map<ResourceName, ref array<string>> s_mWeaponAttachTypeCache = new map<ResourceName, ref array<string>>();
	protected static ref map<ResourceName, ref array<string>> s_mObstructedCache = new map<ResourceName, ref array<string>>();
	protected static ref map<ResourceName, ref array<string>> s_mRequiredCache = new map<ResourceName, ref array<string>>();
	protected static ref map<ResourceName, ref array<string>> s_mMountedCache = new map<ResourceName, ref array<string>>();
	protected static ref map<ResourceName, ref array<string>> s_mFilledSeatCache = new map<ResourceName, ref array<string>>();
	protected static ref map<ResourceName, ref array<ResourceName>> s_mFilledPartCache = new map<ResourceName, ref array<ResourceName>>();
	protected static ref map<ResourceName, string> s_mWeaponSlotTypeCache = new map<ResourceName, string>();

	//------------------------------------------------------------------------------------------------
	//! True only when the weapon is known to refuse it: an unreadable prefab answers false, or it would
	//! silently empty a picker column. RK29_AttachmentPass.FindSeatFor also looks inside mounted parts, so
	//! the dress may seat what this refuses, but never refuses a seat this found.
	static bool WeaponRejectsAttachment(ResourceName weapon, ResourceName attachment)
	{
		if (weapon == ResourceName.Empty || attachment == ResourceName.Empty)
			return false;

		array<string> attachTypes = AttachTypesOf(attachment);
		if (attachTypes.IsEmpty())
			return false;
		array<string> weaponTypes = AttachTypesOf(weapon);
		if (weaponTypes.IsEmpty())
			return RK29_Prefabs.PrefabReadable(weapon);

		if (!MountsAnywhereOn(weapon, attachment))
			return true;

		bool missing;
		string type;
		return AttachmentIllegalGiven(MountedTypesOf(weapon), attachment, missing, type);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool MountsAnywhereOn(ResourceName weapon, ResourceName attachment)
	{
		array<string> seats = {};
		SeatsTakenOn(weapon, attachment, seats);
		return !seats.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! What the attachment requires and what obstructs it, against the `mounted` types; the engine enforces
	//! both in WeaponAttachmentsStorageComponent.CanStoreItem. Exact types, not MountFits: the question is
	//! whether that very part is on the gun. outType is the type at fault, outMissing says it is absent.
	static bool AttachmentIllegalGiven(notnull array<string> mounted, ResourceName attachment,
		out bool outMissing, out string outType)
	{
		outMissing = false;
		outType = "";
		if (attachment == ResourceName.Empty)
			return false;

		foreach (string need : RequiredTypesOf(attachment))
		{
			if (!mounted.Contains(need))
			{
				outMissing = true;
				outType = need;
				return true;
			}
		}

		foreach (string blocker : ObstructedTypesOf(attachment))
		{
			if (mounted.Contains(blocker))
			{
				outType = blocker;
				return true;
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The one rule for what fits a slot. A mount may be a subclass of the slot's (RHS rails take RIS1913,
	//! scopes are RIS1913Short), so never compare spellings or prefixes. Equal names are tested first because
	//! ToType() finds nothing for a class the script type system does not know.
	static bool MountFits(string attachType, string slotType)
	{
		if (attachType == slotType)
			return true;

		typename attach = attachType.ToType();
		typename slot   = slotType.ToType();
		if (!attach || !slot)
			return false;

		return attach.IsInherited(slot);
	}

	//------------------------------------------------------------------------------------------------
	static void SeatsTakenOn(ResourceName weapon, ResourceName attachment, notnull array<string> outSeats)
	{
		outSeats.Clear();

		array<string> attachTypes = AttachTypesOf(attachment);
		array<string> weaponTypes = AttachTypesOf(weapon);
		foreach (string slot : weaponTypes)
		{
			if (outSeats.Contains(slot))
				continue;
			foreach (string mount : attachTypes)
			{
				if (MountFits(mount, slot))
				{
					outSeats.Insert(slot);
					break;
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Never null: an unreadable prefab gives an empty list.
	protected static array<string> ObstructedTypesOf(ResourceName attachment)
	{
		LoadAttachmentRules(attachment);
		return s_mObstructedCache.Get(attachment);
	}

	//------------------------------------------------------------------------------------------------
	protected static array<string> RequiredTypesOf(ResourceName attachment)
	{
		LoadAttachmentRules(attachment);
		return s_mRequiredCache.Get(attachment);
	}

	//------------------------------------------------------------------------------------------------
	//! Fills both caches together, so finding an entry in one means the other has it too.
	protected static void LoadAttachmentRules(ResourceName attachment)
	{
		array<string> cached = s_mObstructedCache.Get(attachment);
		if (cached)
			return;

		array<string> obstructed = {};
		array<string> required = {};
		Resource res = Resource.Load(attachment);
		if (res.IsValid())
		{
			IEntitySource src = res.GetResource().ToEntitySource();
			if (src)
			{
				for (int i = 0, n = src.GetComponentCount(); i < n; i++)
					WalkAttachmentRules(src.GetComponent(i), obstructed, required, 0);
			}
		}

		s_mObstructedCache.Set(attachment, obstructed);
		s_mRequiredCache.Set(attachment, required);
	}

	//------------------------------------------------------------------------------------------------
	//! What the prefab has seated, not the slots it offers: an empty GP-25 slot obstructs nothing, one with a
	//! launcher in it does.
	static array<string> MountedTypesOf(ResourceName weapon)
	{
		array<string> types = s_mMountedCache.Get(weapon);
		if (types)
			return types;

		types = {};
		Resource res = Resource.Load(weapon);
		if (res.IsValid())
		{
			IEntitySource src = res.GetResource().ToEntitySource();
			if (src)
			{
				for (int i = 0, n = src.GetComponentCount(); i < n; i++)
					WalkMountedTypes(src.GetComponent(i), types, 0);
			}
		}
		s_mMountedCache.Set(weapon, types);
		return types;
	}

	//------------------------------------------------------------------------------------------------
	//! The part already on a seat any of these mounts fits. Empty when all of those are bare.
	static ResourceName StandardPartFor(ResourceName weapon, notnull array<string> mounts)
	{
		LoadFilledSeats(weapon);
		array<string> seats = s_mFilledSeatCache.Get(weapon);
		array<ResourceName> parts = s_mFilledPartCache.Get(weapon);
		foreach (int at, string seat : seats)
		{
			foreach (string mount : mounts)
			{
				if (MountFits(mount, seat))
					return parts[at];
			}
		}
		return ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	static array<ResourceName> FilledPartsOf(ResourceName weapon)
	{
		LoadFilledSeats(weapon);
		return s_mFilledPartCache.Get(weapon);
	}

	//------------------------------------------------------------------------------------------------
	static bool MountsFitFilledSeat(ResourceName weapon, notnull array<string> mounts, int at)
	{
		LoadFilledSeats(weapon);
		array<string> seats = s_mFilledSeatCache.Get(weapon);
		if (!seats || !seats.IsIndexValid(at))
			return false;

		foreach (string mount : mounts)
		{
			if (MountFits(mount, seats[at]))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void LoadFilledSeats(ResourceName weapon)
	{
		if (s_mFilledSeatCache.Contains(weapon))
			return;

		array<string> seats = {};
		array<ResourceName> found = {};
		Resource res = Resource.Load(weapon);
		if (res.IsValid())
		{
			IEntitySource src = res.GetResource().ToEntitySource();
			if (src)
			{
				for (int i = 0, n = src.GetComponentCount(); i < n; i++)
					WalkFilledSeats(src.GetComponent(i), seats, found, 0);
			}
		}
		s_mFilledSeatCache.Set(weapon, seats);
		s_mFilledPartCache.Set(weapon, found);
	}

	//------------------------------------------------------------------------------------------------
	//! Seat type and seated part, by the same index. A bare seat is left out.
	protected static void WalkFilledSeats(BaseContainer c, notnull array<string> outSeats,
		notnull array<ResourceName> outParts, int depth)
	{
		if (!c || depth > RK29_Prefabs.PREFAB_WALK_DEPTH)
			return;

		BaseContainer seatType = c.GetObject("AttachmentType");
		BaseContainer slot = c.GetObject("AttachmentSlot");
		if (seatType && slot)
		{
			ResourceName seated;
			if (RK29_Prefabs.SourceEnabled(c) && slot.Get("Prefab", seated) && seated != ResourceName.Empty)
			{
				outSeats.Insert(seatType.GetClassName());
				outParts.Insert(seated);
			}
			return;
		}

		for (int i = 0, n = c.GetNumVars(); i < n; i++)
		{
			string varName = c.GetVarName(i);
			BaseContainer sub = c.GetObject(varName);
			if (sub)
				WalkFilledSeats(sub, outSeats, outParts, depth + 1);
			BaseContainerList list = c.GetObjectArray(varName);
			if (!list)
				continue;
			for (int j = 0, m = list.Count(); j < m; j++)
				WalkFilledSeats(list.Get(j), outSeats, outParts, depth + 1);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Does not descend into the two lists: their members are type classes, with nothing inside.
	protected static void WalkAttachmentRules(BaseContainer c, notnull array<string> outObstructed,
		notnull array<string> outRequired, int depth)
	{
		if (!c || depth > RK29_Prefabs.PREFAB_WALK_DEPTH)
			return;

		CollectTypeList(c, "m_aObstructedAttachmentTypes", outObstructed);
		CollectTypeList(c, "m_aRequiredAttachmentTypes", outRequired);

		for (int i = 0, n = c.GetNumVars(); i < n; i++)
		{
			string varName = c.GetVarName(i);
			if (varName == "m_aObstructedAttachmentTypes" || varName == "m_aRequiredAttachmentTypes")
				continue;
			BaseContainer sub = c.GetObject(varName);
			if (sub)
				WalkAttachmentRules(sub, outObstructed, outRequired, depth + 1);
			BaseContainerList list = c.GetObjectArray(varName);
			if (!list)
				continue;
			for (int j = 0, m = list.Count(); j < m; j++)
				WalkAttachmentRules(list.Get(j), outObstructed, outRequired, depth + 1);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectTypeList(notnull BaseContainer c, string varName, notnull array<string> outTypes)
	{
		BaseContainerList entries = c.GetObjectArray(varName);
		if (!entries)
			return;

		for (int i = 0, n = entries.Count(); i < n; i++)
		{
			BaseContainer entry = entries.Get(i);
			if (entry)
				outTypes.Insert(entry.GetClassName());
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WalkMountedTypes(BaseContainer c, notnull array<string> outTypes, int depth)
	{
		if (!c || depth > RK29_Prefabs.PREFAB_WALK_DEPTH)
			return;

		ResourceName seated;
		if (c.Get("Prefab", seated) && seated != ResourceName.Empty)
		{
			array<string> seatedTypes = AttachTypesOf(seated);
			foreach (string t : seatedTypes)
			{
				if (!outTypes.Contains(t))
					outTypes.Insert(t);
			}
		}

		for (int i = 0, n = c.GetNumVars(); i < n; i++)
		{
			BaseContainer sub = c.GetObject(c.GetVarName(i));
			if (sub)
				WalkMountedTypes(sub, outTypes, depth + 1);
			BaseContainerList list = c.GetObjectArray(c.GetVarName(i));
			if (!list)
				continue;
			for (int j = 0, m = list.Count(); j < m; j++)
				WalkMountedTypes(list.Get(j), outTypes, depth + 1);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A weapon's slot types, or an attachment's own mount: the same classes, so the two can be compared.
	static array<string> AttachTypesOf(ResourceName prefab)
	{
		array<string> types = s_mWeaponAttachTypeCache.Get(prefab);
		if (!types)
		{
			types = {};
			CollectAttachmentTypes(prefab, types);
			s_mWeaponAttachTypeCache.Set(prefab, types);
		}
		return types;
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectAttachmentTypes(ResourceName prefab, notnull array<string> outTypes)
	{
		if (prefab == ResourceName.Empty)
			return;

		Resource res = Resource.Load(prefab);
		if (!res.IsValid())
			return;

		IEntitySource src = res.GetResource().ToEntitySource();
		if (!src)
			return;

		for (int i = 0, n = src.GetComponentCount(); i < n; i++)
			WalkAttachmentTypes(src.GetComponent(i), outTypes, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected static void WalkAttachmentTypes(BaseContainer c, notnull array<string> outTypes, int depth)
	{
		if (!c || depth > RK29_Prefabs.PREFAB_WALK_DEPTH)
			return;

		BaseContainer typeObj = c.GetObject("AttachmentType");
		if (typeObj && RK29_Prefabs.SourceEnabled(c))
			outTypes.Insert(typeObj.GetClassName());

		for (int i = 0, n = c.GetNumVars(); i < n; i++)
		{
			string varName = c.GetVarName(i);
			if (varName == "AttachmentType")
				continue;
			BaseContainer sub = c.GetObject(varName);
			if (sub)
				WalkAttachmentTypes(sub, outTypes, depth + 1);
			BaseContainerList list = c.GetObjectArray(varName);
			if (!list)
				continue;
			for (int j = 0, m = list.Count(); j < m; j++)
				WalkAttachmentTypes(list.Get(j), outTypes, depth + 1);
		}
	}

	//------------------------------------------------------------------------------------------------
	static string WeaponSlotTypeOf(ResourceName prefab)
	{
		string slotType;
		if (s_mWeaponSlotTypeCache.Find(prefab, slotType))
			return slotType;

		Resource res = Resource.Load(prefab);
		if (!res.IsValid())
			return string.Empty;

		IEntitySource src = res.GetResource().ToEntitySource();
		if (!src)
			return string.Empty;

		slotType = string.Empty;
		for (int i = 0, n = src.GetComponentCount(); i < n; i++)
		{
			IEntityComponentSource comp = src.GetComponent(i);
			if (!comp)
				continue;

			typename type = comp.GetClassName().ToType();
			if (!type || !type.IsInherited(WeaponComponent))
				continue;

			slotType = "primary";
			string authored;
			if (comp.Get("WeaponSlotType", authored) && authored != "")
				slotType = authored;
			break;
		}

		s_mWeaponSlotTypeCache.Set(prefab, slotType);
		return slotType;
	}

	//------------------------------------------------------------------------------------------------
	static int FreeWeaponSlot(string slotType, notnull array<int> claimed)
	{
		if (slotType == "secondary")
		{
			if (claimed.Contains(2))
				return -1;
			return 2;
		}

		if (slotType != "primary")
			return -1;
		if (!claimed.Contains(0))
			return 0;
		if (!claimed.Contains(1))
			return 1;
		return -1;
	}

	//------------------------------------------------------------------------------------------------
	//! The wells of what is seated on the weapon. An M203 is no component of the rifle: the rifle names its
	//! prefab in a slot, and the 40mm well is in that file.
	static array<string> SeatedWellsOf(ResourceName weapon)
	{
		array<string> wells = s_mSeatedWellsCache.Get(weapon);
		if (wells)
			return wells;

		wells = {};
		Resource res = Resource.Load(weapon);
		if (res.IsValid())
		{
			IEntitySource src = res.GetResource().ToEntitySource();
			if (src)
			{
				for (int i = 0, n = src.GetComponentCount(); i < n; i++)
					WalkSeatedWells(src.GetComponent(i), wells, 0);
			}
		}
		s_mSeatedWellsCache.Set(weapon, wells);
		return wells;
	}

	//------------------------------------------------------------------------------------------------
	protected static void WalkSeatedWells(BaseContainer c, notnull array<string> outWells, int depth)
	{
		if (!c || depth > RK29_Prefabs.PREFAB_WALK_DEPTH)
			return;

		ResourceName seated;
		if (c.Get("Prefab", seated) && seated != ResourceName.Empty)
		{
			foreach (string w : WellsOf(seated))
			{
				if (!outWells.Contains(w))
					outWells.Insert(w);
			}
		}

		for (int i = 0, n = c.GetNumVars(); i < n; i++)
		{
			BaseContainer sub = c.GetObject(c.GetVarName(i));
			if (sub)
				WalkSeatedWells(sub, outWells, depth + 1);
			BaseContainerList list = c.GetObjectArray(c.GetVarName(i));
			if (!list)
				continue;
			for (int j = 0, m = list.Count(); j < m; j++)
				WalkSeatedWells(list.Get(j), outWells, depth + 1);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The well classes of all its muzzles. An unreadable prefab answers empty but is not cached, which is
	//! how PresentsNoWell tells it from a gun with no well.
	static array<string> WellsOf(ResourceName weapon)
	{
		array<string> wells;
		if (s_mWellsCache.Find(weapon, wells))
			return wells;

		wells = {};
		Resource res = Resource.Load(weapon);
		if (!res.IsValid())
			return wells;

		IEntitySource src = res.GetResource().ToEntitySource();
		if (src)
		{
			for (int i = 0, n = src.GetComponentCount(); i < n; i++)
				CollectWells(src.GetComponent(i), wells, 0);
		}
		s_mWellsCache.Set(weapon, wells);
		return wells;
	}

	//------------------------------------------------------------------------------------------------
	//! True only for a prefab that was read and has no well, such as the M72. An unreadable one answers
	//! false, so a caller keeps its safeguard.
	static bool PresentsNoWell(ResourceName weapon)
	{
		return WellsOf(weapon).IsEmpty() && s_mWellsCache.Contains(weapon);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectWells(BaseContainer container, notnull array<string> wells, int depth)
	{
		if (!container || depth > 4)
			return;

		BaseContainer well = container.GetObject("MagazineWell");
		if (well)
		{
			string wellType = well.GetClassName();
			if (wellType != "" && !wells.Contains(wellType))
				wells.Insert(wellType);
		}

		BaseContainerList children = container.GetObjectArray("components");
		if (!children)
			return;
		for (int i = 0, n = children.Count(); i < n; i++)
			CollectWells(children.Get(i), wells, depth + 1);
	}

	//------------------------------------------------------------------------------------------------
	//! The MagazineTemplate of the weapon's own prefab.
	static ResourceName DefaultMagOf(ResourceName weapon)
	{
		if (weapon == ResourceName.Empty)
			return ResourceName.Empty;

		ResourceName mag;
		if (s_mDefaultMagCache.Find(weapon, mag))
			return mag;

		Resource res = Resource.Load(weapon);
		if (res.IsValid())
		{
			IEntitySource src = res.GetResource().ToEntitySource();
			if (src)
			{
				for (int i = 0, n = src.GetComponentCount(); i < n; i++)
				{
					mag = FindMagTemplate(src.GetComponent(i), 0);
					if (mag != ResourceName.Empty)
						break;
				}
			}
		}

		s_mDefaultMagCache.Set(weapon, mag);
		return mag;
	}

	//------------------------------------------------------------------------------------------------
	protected static ResourceName FindMagTemplate(BaseContainer container, int depth)
	{
		if (!container || depth > 4)
			return ResourceName.Empty;

		ResourceName mag;
		container.Get("MagazineTemplate", mag);
		if (mag != ResourceName.Empty)
			return mag;

		BaseContainerList children = container.GetObjectArray("components");
		if (!children)
			return ResourceName.Empty;
		for (int i = 0, n = children.Count(); i < n; i++)
		{
			mag = FindMagTemplate(children.Get(i), depth + 1);
			if (mag != ResourceName.Empty)
				return mag;
		}
		return ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	static void ClearCaches()
	{
		s_mDefaultMagCache.Clear();
		s_mWellsCache.Clear();
		s_mSeatedWellsCache.Clear();
		s_mWeaponAttachTypeCache.Clear();
		s_mObstructedCache.Clear();
		s_mRequiredCache.Clear();
		s_mMountedCache.Clear();
		s_mFilledSeatCache.Clear();
		s_mFilledPartCache.Clear();
		s_mWeaponSlotTypeCache.Clear();
	}
}
