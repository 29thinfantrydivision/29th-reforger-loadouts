//------------------------------------------------------------------------------------------------
//! What a gun or an attachment prefab says about itself: wells, seats, what is on it and what it mounts.
//! 
//! Do not factor the repeated three-line prefab loads into a helper that returns the source. The Resource is
//! what keeps the prefab alive, so a helper hands back a source in freed memory that reads as declaring nothing.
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
	//! True when the weapon is known not to take this attachment. A prefab that cannot be read
	//! answers false - an unreadable resource must never silently empty a picker column.
	//!
	//! The offer-side shell over MountFits (RK29_AttachmentPass.FindSeatFor is the apply-side one). It
	//! reads the weapon prefab's own merged tree, so slots on a mounted sub-entity (a UGL's own
	//! rail) are invisible here; the live search looks deeper on purpose, so it may seat something
	//! this never promised but can never refuse something it did.
	//!
	//! Three refusals: no seat fits, something on the gun obstructs it, or something required is
	//! absent - the engine enforces the last two in WeaponAttachmentsStorageComponent.CanStoreItem.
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

		// obstruction and prerequisite rules against what this weapon's prefab already carries -
		// same body the legality pass runs over a kit's picked set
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
	//! The prerequisite and obstruction rules, against a mounted set the caller supplies - the
	//! weapon prefab's own for WeaponRejectsAttachment, the set a kit's picks will build for the
	//! legality pass. Attachments declare both lists on one
	//! SCR_WeaponAttachmentObstructionAttributes, so nobody maintains a list of exceptions.
	//!
	//! Exact type match, not MountFits, on both halves: this asks whether a named part is on the
	//! gun, and letting a subclass answer for its base would invent a rule the data does not make.
	//!
	//! Out-params carry which type and which way round, never a sentence. outType "" and outMissing
	//! false on a false return.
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
	//! The attachment-to-slot compatibility rule, and the only one in the mod. A slot names the
	//! loosest mount it accepts; an attachment names its own, which may be a subclass of that - RHS
	//! types the M40's rail AttachmentOpticsRIS1913 and its scopes AttachmentOpticsRIS1913Short, and
	//! the engine mounts them fine. So ask the type system, never compare spellings. Prefix matching
	//! is wrong too: AttachmentOpticsDovetailUK59 inherits straight from AttachmentOptics.
	//!
	//! Spelling equality is tested before ToType() on purpose: a class the script type system does
	//! not know resolves to no typename, and two identical spellings still have to match.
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
	//! Which of the weapon's declared seat types this attachment answers. Weapon-relative on
	//! purpose: one group may legitimately offer a carry-handle sight and an AK dovetail sight that
	//! never fit the same gun. RK29_LintAttachments.VerifyAttachmentSeats compares these lists to catch a
	//! group whose entries fill disjoint seats - the one incoherence a derived seat cannot repair.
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
	//! Never null - an unreadable prefab caches an empty list.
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
	//! One read fills both rule lists - they are authored side by side on the same
	//! SCR_WeaponAttachmentObstructionAttributes. The two caches are written together and only
	//! together, which is what lets the obstructed one answer the "already loaded?" question.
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
	//! What is actually seated on the weapon by its prefab, not the slots it merely offers: an
	//! AK-74N declares an empty GP-25 slot, the grenadier's rifle the same slot with a launcher in
	//! it, and only the second obstructs anything.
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
	//! The part the weapon prefab already has on a seat any of these mounts would take. Empty when
	//! every such seat is bare.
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
	//! Seat type and seated part, index-paired. A bare seat is left out.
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
	//! Both rule arrays out of one recursion. Neither is descended into: its members are the
	//! AttachmentType classes, so recursing finds nothing while costing the walk.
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
				// guarded as WalkSeatedWells guards: the walk reaches one seated prefab down more
				// than one var, and a type listed twice is still one seat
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
	//! A weapon's slots and an attachment's own mount are the same AttachmentType classes, which is
	//! what makes intersecting the two sides meaningful.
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
	//! Wells of prefabs seated in this weapon's slots, not the weapon's own. The M203 is not a
	//! component of the rifle - the rifle authors an AttachmentSlot whose default Prefab is
	//! UGL_M203_short, and the 40mm well lives in that file.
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
	//! MagazineWell class names a weapon prefab accepts, across all its muzzles. A prefab that
	//! cannot be read answers empty but is NOT cached: an unreadable resource must never be
	//! remembered as a gun with no well (PresentsNoWell reads the cache to tell the two apart).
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
	//! True only for a prefab that was read and has no magazine well (the M72, whose rocket is not
	//! a magazine). An unreadable prefab answers false, so a caller that would skip a safeguard
	//! for a well-less gun keeps the safeguard where the truth is unknown.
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
	//! The weapon prefab's own authored magazine (MagazineTemplate, merged view), cached.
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
