//------------------------------------------------------------------------------------------------
//! Packs what a kit carries into the clothes and rigs it wears.
//------------------------------------------------------------------------------------------------
class RK29_CargoPlanner
{
	//! Above this many of one item, "keep the stack together" stops outranking where the item is
	//! supposed to live. Ammo is meant to be distributed; consumables are not.
	protected static const int COHESION_MAX_STACK = 3;

	//! PreferenceRank of a container the preference list never named: after every listed one, still
	//! usable.
	protected static const int PREF_UNLISTED = 99;

	//! What a container hangs on, said the way a preference list is authored ("bandages in the
	//! uniform"). Wire values - the .conf preference lists spell these strings out.
	protected static const string KIND_RIG = "rig";
	protected static const string KIND_PACK = "pack";
	protected static const string KIND_TROUSER = "trouser";
	protected static const string KIND_UNIFORM = "uniform";
	protected static const string KIND_OTHER = "other";

	// ======================================================================== placement

	//------------------------------------------------------------------------------------------------
	//! The placement model. Containers are the body's cargo storages the inventory manager owns,
	//! emitted highest engine storage priority first; an EquipmentStorageComponent becomes one
	//! container per named slot, because it only ever accepts an item asked for by that slot. Each
	//! inherits the kind of the garment it hangs on - rig, pack, trouser, uniform, other - so a
	//! batch's preference list reads the way people speak ("bandages in the uniform"). Items go in
	//! most-constrained-first, ties to the physically largest: the order is geometry, never
	//! importance, and the authored keep rank decides only what gives way. Among containers that
	//! accept an item, the score protects space scarce items still need, then prefers a free named
	//! mount, then the authored preference, then keeping a small stack together (magazines sit
	//! cohesion out). The ladder per item is ChooseContainer -> EvictAndPlace (one occupant moves
	//! aside, re-issued at its new home) -> MakeRoomByRank (something less important comes out, one
	//! at a time and from one container) -> one last retry of everything displaced, with no right to
	//! displace in turn. Only then is it a drop - unless a weapon slot the kit left empty can take the
	//! largest item that is a weapon, freeing its container for another retry (HoldOverflowInWeaponSlots).

	//------------------------------------------------------------------------------------------------
	//! Largest-first so bulky items claim pouch space before filler. Prefabs that fit nowhere land
	//! in droppedItems.
	static void DressItems(SCR_InventoryStorageManagerComponent manager, EquipedWeaponStorageComponent weaponStorage, IEntity character, RK29_KitStruct kit, array<ResourceName> droppedItems)
	{
		// one grenade rides the throwable slot instead of cargo - free capacity that prevents pouch
		// overfill. Frags first to mirror authored priming.
		ResourceName primed = RK29_WeaponPass.PrimeGrenadeSlot(manager, weaponStorage, character, kit);

		// one state object from here down: index-aligned columns of one table, never loose
		// parallel arrays a sort can separate
		RK29_PlacementState st = new RK29_PlacementState();
		CollectCargoContainers(character, kit, st);

		bool primedSkipped = primed == ResourceName.Empty;
		foreach (RK29_KitItemBatch batch : kit.m_aItems)
		{
			foreach (ResourceName item : batch.m_aPrefabs)
			{
				// exactly one copy: the one already riding the throwable slot
				if (!primedSkipped && item == primed)
				{
					primedSkipped = true;
					continue;
				}
				st.m_aItems.Insert(item);
				st.m_aPrefs.Insert(batch.m_aPreferred);
				st.m_aRanks.Insert(batch.m_iKeepRank);
				st.m_aCargoOnly.Insert(batch.m_bCargoOnly);
			}
		}

		// no plan cache: replaying an earlier solve saved a few ms of a fifteen-ms apply - the
		// entity churn is the cost, not the solve - and was a second path that could disagree
		SolvePlacement(manager, st, droppedItems);
		HoldOverflowInWeaponSlots(manager, weaponStorage, kit, st, droppedItems);

		if (!droppedItems.IsEmpty())
			RK29_DressPass.Note(string.Format("[RK29] %1 item(s) did not fit and were dropped",
				droppedItems.Count()), LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! Cargo containers on the body in a deterministic order. What counts as one is IsCargoStorage,
	//! shared with the strip that empties them; the one exclusion this pass adds is stated below.
	protected static void CollectCargoContainers(IEntity character, RK29_KitStruct kit, notnull RK29_PlacementState st)
	{
		map<string, string> garmentKind = new map<string, string>();
		foreach (string slotName, ResourceName garment : kit.m_mClothing)
			garmentKind.Set(FilePath.StripPath("" + garment), KindOfDressSlot(slotName));

		array<BaseInventoryStorageComponent> all = {};
		RK29_BodyStorages.CollectBodyStorages(character, all);

		// What the inventory manager owns. The Lifchik GL vest's grenade-belt accessory carries a
		// universal storage the manager never registers: it accepts anything, shows nothing, and
		// everything spawned into it is gone by the next frame - fifteen magazines went there.
		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(
			character.FindComponent(SCR_InventoryStorageManagerComponent));
		array<BaseInventoryStorageComponent> managed = {};
		if (manager)
			manager.GetStorages(managed);

		array<BaseInventoryStorageComponent> rawContainers = {};
		array<int> rawSlotIds = {};
		array<string> rawKeys = {};
		array<string> rawKinds = {};
		array<int> rawPrios = {};

		map<string, int> seen = new map<string, int>();
		foreach (BaseInventoryStorageComponent storage : all)
		{
			if (!RK29_BodyStorages.IsCargoStorage(storage, character))
				continue;
			// the one exclusion this pass adds over the shared predicate, for the reason above
			if (manager && !managed.Contains(storage))
			{
				RK29_Log.Trace("[RK29] container skipped - not managed by the inventory: "
					+ RK29_PrefabName.OwnerFileOf(storage));
				continue;
			}

			string owner = RK29_PrefabName.OwnerFileOf(storage);
			int ordinal = 0;
			seen.Find(owner, ordinal);
			seen.Set(owner, ordinal + 1);

			string kind = KindOfContainer(storage, garmentKind);

			// equipment storages are named typed slots (the ALICE flashlight strap, a scabbard
			// mount): they accept an item only when asked for that specific slot, never as a bag,
			// so each slot becomes its own container here
			if (EquipmentStorageComponent.Cast(storage))
			{
				for (int s = 0, sn = storage.GetSlotsCount(); s < sn; s++)
				{
					InventoryStorageSlot namedSlot = storage.GetSlot(s);
					if (!namedSlot)
						continue;

					rawContainers.Insert(storage);
					rawSlotIds.Insert(namedSlot.GetID());
					rawKeys.Insert(owner + "#" + ordinal.ToString() + "/" + namedSlot.GetSourceName());
					rawKinds.Insert(kind);
					rawPrios.Insert(storage.GetPriority());
				}
				continue;
			}

			rawContainers.Insert(storage);
			rawSlotIds.Insert(-1);
			rawKeys.Insert(owner + "#" + ordinal.ToString());
			rawKinds.Insert(kind);
			rawPrios.Insert(storage.GetPriority());
		}

		EmitByPriority(st, rawContainers, rawSlotIds, rawKeys, rawKinds, rawPrios);
	}

	//------------------------------------------------------------------------------------------------
	//! The collected containers into the state, highest engine storage priority first and
	//! body-traversal order among equals. Pressing R walks the body the same way and takes the first
	//! compatible magazine, so filling in this order leaves the last-declared magazines - the
	//! tracers - where the reload search reaches them last. A selection sort: five aligned columns.
	protected static void EmitByPriority(notnull RK29_PlacementState st,
		notnull array<BaseInventoryStorageComponent> rawContainers, notnull array<int> rawSlotIds,
		notnull array<string> rawKeys, notnull array<string> rawKinds, notnull array<int> rawPrios)
	{
		int nRaw = rawContainers.Count();
		array<bool> emitted = {};
		for (int i = 0; i < nRaw; i++)
			emitted.Insert(false);

		for (int e = 0; e < nRaw; e++)
		{
			int pick = -1;
			for (int i = 0; i < nRaw; i++)
			{
				if (emitted[i])
					continue;
				if (pick == -1 || rawPrios[i] > rawPrios[pick])
					pick = i;
			}
			if (pick == -1)
				break;

			emitted[pick] = true;
			st.m_aContainers.Insert(rawContainers[pick]);
			st.m_aSlotIds.Insert(rawSlotIds[pick]);
			st.m_aKeys.Insert(rawKeys[pick]);
			st.m_aKinds.Insert(rawKinds[pick]);
			RK29_Log.Trace(string.Format("[RK29] container %1 priority=%2 %3", e, rawPrios[pick], rawKeys[pick]));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The five names are the body prefab's dress slots, as the kit authors them; a slot spelt any
	//! other way degrades to KIND_OTHER, which costs the container its preference, not its use.
	protected static string KindOfDressSlot(string slotName)
	{
		if (slotName == "Vest" || slotName == "ArmoredVest")
			return KIND_RIG;
		if (slotName == "Back")
			return KIND_PACK;
		if (slotName == "Pants")
			return KIND_TROUSER;
		if (slotName == "Jacket")
			return KIND_UNIFORM;
		return KIND_OTHER;
	}

	//------------------------------------------------------------------------------------------------
	//! A container inherits the kind of the garment it hangs on, so preferences can be written the
	//! way people say them ("bandages in the uniform") instead of by filename.
	protected static string KindOfContainer(BaseInventoryStorageComponent storage, map<string, string> garmentKind)
	{
		// climb by containment, not by entity parent: everything worn is parented to the character,
		// so a mag pouch only finds its vest by asking which storage holds it
		IEntity e = storage.GetOwner();
		int guard = 0;
		while (e && guard < 8)
		{
			string kind;
			if (garmentKind.Find(RK29_PrefabName.FileOf(e), kind))
				return kind;

			InventoryItemComponent iic = InventoryItemComponent.Cast(e.FindComponent(InventoryItemComponent));
			if (!iic)
				break;
			InventoryStorageSlot parentSlot = iic.GetParentSlot();
			if (!parentSlot || !parentSlot.GetStorage())
				break;

			e = parentSlot.GetStorage().GetOwner();
			guard++;
		}
		return KIND_OTHER;
	}

	//------------------------------------------------------------------------------------------------
	//! Constraint-first placement, eligibility from the engine's own fit test so no item or container
	//! type knowledge lives here. Items with the fewest homes go first, and among containers that
	//! accept an item we avoid space still-unplaced scarce items depend on.
	protected static void SolvePlacement(SCR_InventoryStorageManagerComponent manager, notnull RK29_PlacementState st, array<ResourceName> droppedItems)
	{
		BuildEligibility(st);

		array<int> order = {};
		OrderByConstraint(st, order);

		foreach (int idx : order)
		{
			if (!PlaceOne(manager, st, idx, true))
			{
				droppedItems.Insert(st.m_aItems[idx]);
				RK29_DressPass.Note(string.Format("[RK29] dropped: %1", st.m_aItems[idx]), LogLevel.WARNING);
			}
		}

		// what gave way is tried again, without the right to displace anything itself: the body is
		// in its final shape now. Only then is it a drop.
		foreach (int again : st.m_aDisplaced)
		{
			if (st.m_aPlaced[again])
				continue;
			if (!PlaceOne(manager, st, again, false))
			{
				droppedItems.Insert(st.m_aItems[again]);
				RK29_DressPass.Note(string.Format("[RK29] dropped (gave way): %1", st.m_aItems[again]), LogLevel.WARNING);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void HoldOverflowInWeaponSlots(SCR_InventoryStorageManagerComponent manager,
		EquipedWeaponStorageComponent weaponStorage, notnull RK29_KitStruct kit,
		notnull RK29_PlacementState st, notnull array<ResourceName> droppedItems)
	{
		if (!weaponStorage || droppedItems.IsEmpty())
			return;

		array<int> claimed = {};
		foreach (int used, ResourceName weapon : kit.m_mWeapons)
			claimed.Insert(used);

		array<int> held = {};
		while (!droppedItems.IsEmpty())
		{
			int best = -1;
			int bestSlot = -1;
			for (int i = 0, n = st.m_aItems.Count(); i < n; i++)
			{
				if (held.Contains(i))
					continue;

				int slot = RK29_KitCompose.FreeWeaponSlot(
					RK29_KitCompose.WeaponSlotTypeOf(st.m_aItems[i]), claimed);
				if (slot < 0 || (best != -1 && !HoldsBetter(st, i, best)))
					continue;

				best = i;
				bestSlot = slot;
			}
			if (best == -1)
				return;

			claimed.Insert(bestSlot);
			IEntity spawned;
			if (!RK29_DressPass.SpawnInto(manager, st.m_aItems[best], weaponStorage, bestSlot, spawned))
				continue;

			held.Insert(best);
			if (!st.m_aPlaced[best])
			{
				droppedItems.RemoveItemOrdered(st.m_aItems[best]);
				continue;
			}

			TakeOut(manager, st, best);
			RetryDropped(manager, st, held, droppedItems);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void RetryDropped(SCR_InventoryStorageManagerComponent manager,
		notnull RK29_PlacementState st, notnull array<int> held,
		notnull array<ResourceName> droppedItems)
	{
		array<int> dropped = {};
		for (int i = 0, n = st.m_aItems.Count(); i < n; i++)
		{
			if (!st.m_aPlaced[i] && !held.Contains(i))
				dropped.Insert(i);
		}

		int displacedBefore = st.m_aDisplaced.Count();
		foreach (int again : dropped)
		{
			if (PlaceOne(manager, st, again, false))
				droppedItems.RemoveItemOrdered(st.m_aItems[again]);
		}

		for (int d = displacedBefore, dn = st.m_aDisplaced.Count(); d < dn; d++)
		{
			int lost = st.m_aDisplaced[d];
			if (st.m_aPlaced[lost] || held.Contains(lost) || dropped.Contains(lost))
				continue;
			if (!PlaceOne(manager, st, lost, false))
				droppedItems.Insert(st.m_aItems[lost]);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HoldsBetter(notnull RK29_PlacementState st, int candidate, int incumbent)
	{
		float candidateVolume = RK29_StorageFit.ItemVolume(st.m_aItems[candidate]);
		float incumbentVolume = RK29_StorageFit.ItemVolume(st.m_aItems[incumbent]);
		if (candidateVolume != incumbentVolume)
			return candidateVolume > incumbentVolume;
		return !st.m_aPlaced[candidate] && st.m_aPlaced[incumbent];
	}

	//------------------------------------------------------------------------------------------------
	//! Which containers each item may go in, asked of the engine's own fit test. Sizes the per-item
	//! columns of the state at the same time, being the first pass that knows how many items exist.
	protected static void BuildEligibility(notnull RK29_PlacementState st)
	{
		int nItems = st.m_aItems.Count();
		int nCont = st.m_aContainers.Count();

		for (int i = 0; i < nItems; i++)
		{
			array<int> fits = {};
			for (int c = 0; c < nCont; c++)
			{
				if (st.m_aCargoOnly[i] && st.m_aSlotIds[c] != -1)
					continue;
				if (RK29_StorageFit.CanTake(st.m_aItems[i], st.m_aContainers[c], st.m_aSlotIds[c]))
					fits.Insert(c);
			}
			st.m_aEligible.Insert(fits);

			st.m_aPlaced.Insert(false);
			st.m_aHome.Insert(-1);
			st.m_aSpawned.Insert(null);
			st.m_aSeq.Insert(-1);
		}

		// one line per container, with how many distinct items of this kit the engine says it
		// accepts: one means a dedicated home, zero means dead weight. Only counted when it prints.
		if (RK29_Log.s_bVerbose)
		{
			for (int c = 0; c < nCont; c++)
			{
				array<ResourceName> distinct = {};
				for (int i = 0; i < nItems; i++)
				{
					if (st.m_aEligible[i].Contains(c) && !distinct.Contains(st.m_aItems[i]))
						distinct.Insert(st.m_aItems[i]);
				}
				RK29_Log.Trace(string.Format("[RK29] container %1 [%2] slot=%3 accepts=%4", st.m_aKeys[c], st.m_aKinds[c], st.m_aSlotIds[c], distinct.Count()));
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Placement order is geometry, not importance. Most constrained first, ties by physically
	//! largest (what MaxItemSize gates on). The authored keep rank never touches this order - it
	//! decides what gives way (MakeRoomByRank). Ranking the insertion instead was tried and is
	//! exactly wrong: the fattest items are authored last, and last-in on a fragmented body is never
	//! in. Insertion sort, because it is stable.
	protected static void OrderByConstraint(notnull RK29_PlacementState st, notnull array<int> outOrder)
	{
		for (int i = 0, nItems = st.m_aItems.Count(); i < nItems; i++)
		{
			int at = outOrder.Count();
			for (int o = 0, on = outOrder.Count(); o < on; o++)
			{
				int j = outOrder[o];
				bool fewer = st.m_aEligible[i].Count() < st.m_aEligible[j].Count();
				bool sameButBigger = st.m_aEligible[i].Count() == st.m_aEligible[j].Count()
					&& RK29_StorageFit.ItemMaxDimension(st.m_aItems[i]) > RK29_StorageFit.ItemMaxDimension(st.m_aItems[j]);
				if (fewer || sameButBigger)
				{
					at = o;
					break;
				}
			}
			// InsertAt's contract wants an index below Count(); the last position appends instead
			if (at < outOrder.Count())
				outOrder.InsertAt(i, at);
			else
				outOrder.Insert(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One item into the body: the container the rules choose, else room made by moving an occupant
	//! (EvictAndPlace), else - when allowed - room made by taking out something less important
	//! (MakeRoomByRank). False means it goes nowhere.
	protected static bool PlaceOne(SCR_InventoryStorageManagerComponent manager, notnull RK29_PlacementState st, int idx, bool mayDisplace)
	{
		ResourceName item = st.m_aItems[idx];

		int chosen = ChooseContainer(st, idx);
		if (chosen == -1)
			chosen = EvictAndPlace(manager, st, idx);

		// still nowhere: something less important gives way, one item at a time. Victims come from
		// One container while it has any - room only adds up inside a single container, so emptying
		// a pouch of a frag and the pack of a smoke frees two half-spaces that fit nothing.
		int roomIn = -1;
		while (chosen == -1 && mayDisplace)
		{
			int victim = MakeRoomByRank(manager, st, idx, roomIn);
			if (victim == -1)
				break;
			st.m_aDisplaced.Insert(victim);
			chosen = ChooseContainer(st, idx);
		}

		if (chosen == -1)
			return false;

		IEntity got;
		if (!RK29_DressPass.SpawnInto(manager, item, st.m_aContainers[chosen], st.m_aSlotIds[chosen], got))
		{
			RK29_DressPass.Note(string.Format("[RK29] insert refused: %1 -> %2", item, st.m_aKeys[chosen]),
				LogLevel.WARNING);
			return false;
		}

		st.m_aPlaced[idx] = true;
		st.m_aHome[idx] = chosen;
		st.m_aSeq[idx] = st.m_iNextSeq;
		st.m_iNextSeq++;
		// the entity, so it can be taken back out later. The manager's callback answers through
		// replication, which a preview body has none of, so the container is asked directly then.
		if (!got)
			got = NewestItemIn(st.m_aContainers[chosen], item, st.m_aSpawned);
		st.m_aSpawned[idx] = got;
		st.m_mStackHome.Set(item, chosen);
		RK29_Log.Trace("[RK29] placed: " + FilePath.StripPath("" + item) + " -> " + st.m_aKeys[chosen]);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The item of this prefab that no placed index accounts for - the one just spawned. Scanned
	//! from the back, where the newest arrival sits.
	protected static IEntity NewestItemIn(BaseInventoryStorageComponent container, ResourceName prefab, array<IEntity> tracked)
	{
		if (!container)
			return null;
		array<IEntity> held = {};
		container.GetAll(held, false);   // its own slots, not what sits in pouches hung on it
		for (int i = held.Count() - 1; i >= 0; i--)
		{
			IEntity e = held[i];
			if (!e || tracked.Contains(e))
				continue;
			if (RK29_PrefabName.Of(e) == prefab)
				return e;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Takes one placed item out to make room for `idx`: the least important thing (highest keep
	//! rank, strictly above idx's own) in a container idx could use; among equals the one placed
	//! last, so a stack is eaten from its tail. Returns the item index removed, or -1.
	//! `roomIn` is the container the previous victim left, passed back in for a repeat because freed
	//! space only adds up within one container; it comes back as the container this victim left.
	static int MakeRoomByRank(SCR_InventoryStorageManagerComponent manager, notnull RK29_PlacementState st, int idx, inout int roomIn)
	{
		int victim = PickVictim(st, idx, roomIn);
		if (victim == -1 && roomIn != -1)
			victim = PickVictim(st, idx, -1);
		if (victim == -1)
			return -1;

		int from = TakeOut(manager, st, victim);
		RK29_Log.Trace("[RK29] gave way: " + FilePath.StripPath("" + st.m_aItems[victim]) + " (rank "
			+ st.m_aRanks[victim].ToString() + ") out of " + st.m_aKeys[from] + " for "
			+ FilePath.StripPath("" + st.m_aItems[idx]) + " (rank " + st.m_aRanks[idx].ToString() + ")");

		roomIn = from;
		return victim;
	}

	//------------------------------------------------------------------------------------------------
	//! One placed item back out of its container, through the manager so the bookkeeping is the
	//! engine's own; the stack home goes with it. Returns the container it left.
	protected static int TakeOut(SCR_InventoryStorageManagerComponent manager, notnull RK29_PlacementState st, int idx)
	{
		int from = st.m_aHome[idx];
		IEntity leaving = st.m_aSpawned[idx];
		// null for an item the local route carried as weight rather than as an entity
		if (leaving)
			RK29_DressPass.ForceDelete(manager, leaving);

		st.m_aPlaced[idx] = false;
		st.m_aHome[idx] = -1;
		st.m_aSpawned[idx] = null;
		st.m_aSeq[idx] = -1;

		// a stack whose last copy just left a container must not keep steering copies there
		int stackAt;
		if (st.m_mStackHome.Find(st.m_aItems[idx], stackAt) && stackAt == from)
		{
			bool anyLeft = false;
			for (int j = 0, n = st.m_aItems.Count(); j < n && !anyLeft; j++)
				anyLeft = st.m_aPlaced[j] && st.m_aHome[j] == from && st.m_aItems[j] == st.m_aItems[idx];
			if (!anyLeft)
				st.m_mStackHome.Remove(st.m_aItems[idx]);
		}

		return from;
	}

	//------------------------------------------------------------------------------------------------
	//! The victim MakeRoomByRank would take: placed, strictly less important than idx, in a container
	//! idx could use (and in `onlyIn` when that names one); highest rank first, then placed latest.
	protected static int PickVictim(notnull RK29_PlacementState st, int idx, int onlyIn)
	{
		int victim = -1;
		for (int j = 0, n = st.m_aItems.Count(); j < n; j++)
		{
			if (!st.m_aPlaced[j] || st.m_aRanks[j] <= st.m_aRanks[idx] || !st.m_aSpawned[j])
				continue;
			if (onlyIn != -1 && st.m_aHome[j] != onlyIn)
				continue;
			if (!st.m_aEligible[idx].Contains(st.m_aHome[j]))
				continue;
			if (victim == -1 || st.m_aRanks[j] > st.m_aRanks[victim]
				|| (st.m_aRanks[j] == st.m_aRanks[victim] && st.m_aSeq[j] > st.m_aSeq[victim]))
				victim = j;
		}
		return victim;
	}

	//------------------------------------------------------------------------------------------------
	//! Among containers that accept the item right now: protect space that scarce unplaced
	//! items still need, then honour the category preference.
	protected static int ChooseContainer(notnull RK29_PlacementState st, int idx)
	{
		ResourceName item = st.m_aItems[idx];

		// how much of this item is still to come - a stack would rather live in one place
		int remaining = 0;
		for (int r = 0, rn = st.m_aItems.Count(); r < rn; r++)
		{
			if (!st.m_aPlaced[r] && st.m_aItems[r] == item)
				remaining++;
		}

		int home = -1;
		st.m_mStackHome.Find(item, home);
		array<string> wanted = st.m_aPrefs[idx];

		// an item with barely anywhere to go should take the space it needs rather than politely
		// avoiding it, or belt boxes would step aside for each other and end up in the pack
		bool itemIsScarce = st.m_aEligible[idx].Count() <= 2;

		// magazines pack strictly best-container-first instead of clumping - see StacksTogether()
		bool stacks = StacksTogether(item);

		// The score, strongest field first; lower wins each field in turn, and a full tie goes to
		// the earliest container - which CollectCargoContainers ordered by storage priority.
		//   [0] penalty  - never strand a scarce item
		//   [1] tier     - a mount is free capacity
		//   [2] listed   - stay somewhere the item was said to belong
		//   [3] cohesion - join the rest of your stack (magazines: never)
		//   [4] whole    - start a stack where all of it fits (magazines: never)
		//   [5] detail   - uniform before trouser, outer mounts first
		array<int> score = { 0, 0, 0, 0, 0, 0 };
		array<int> bestScore = { 0, 0, 0, 0, 0, 0 };
		int best = -1;

		foreach (int c : st.m_aEligible[idx])
		{
			if (!RK29_StorageFit.CanTake(item, st.m_aContainers[c], st.m_aSlotIds[c]))
				continue;

			int penalty = 0;
			if (!itemIsScarce)
			{
				for (int j = 0, n = st.m_aItems.Count(); j < n; j++)
				{
					if (j == idx || st.m_aPlaced[j])
						continue;
					if (st.m_aEligible[j].Count() <= 2 && st.m_aEligible[j].Contains(c))
						penalty++;
				}
			}

			// a named slot is a purpose-built mount: it costs no cargo volume, so taking it is free
			// capacity rather than a matter of taste. Between two mounts the outer layer wins.
			int tier = 1;
			int detail = PreferenceRank(wanted, st.m_aKeys[c], st.m_aKinds[c]);
			int listed = 1;
			if (detail < PREF_UNLISTED)
				listed = 0; // somewhere the item was actually said to belong
			if (st.m_aSlotIds[c] != -1)
			{
				tier = 0;
				detail = LayerRank(st.m_aKinds[c]);
				listed = 0;
			}

			// keep a stack together when nothing more important disagrees. Below scarcity, mounts
			// and preference, so neither can push an item somewhere it should not go. Magazines
			// sit both rules out.
			int cohesion = 1;
			if (stacks && home == c)
				cohesion = 0;

			// keeping a stack whole only outranks preference for small stacks: a pair of
			// tourniquets belongs in one pocket, seven magazines belong in the mag pouches
			int whole = 1;
			if (stacks
				&& remaining <= COHESION_MAX_STACK
				&& st.m_aContainers[c].GetEstimatedCountFitForResource(item) >= remaining)
				whole = 0;

			score[0] = penalty;
			score[1] = tier;
			score[2] = listed;
			score[3] = cohesion;
			score[4] = whole;
			score[5] = detail;

			bool better = best == -1;
			if (!better)
			{
				for (int s = 0, sn = score.Count(); s < sn; s++)
				{
					if (score[s] == bestScore[s])
						continue;
					better = score[s] < bestScore[s];
					break;
				}
			}

			if (better)
			{
				best = c;
				for (int s = 0, sn = score.Count(); s < sn; s++)
					bestScore[s] = score[s];
			}
		}
		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a stack of this item wants to live in one container. Magazines are the one class whose
	//! order survives the apply: pressing R walks the body by storage priority and loads the first
	//! compatible magazine, so cohesion would let a small last-declared stack (the two tracers) claim
	//! a fresh high-priority pouch and be first up the spout. Medical and gadgets still stack.
	//! "Is this a magazine" is asked of the prefab (RK29_KitCompose.IsMagazine), never of where it is
	//! filed: the SMAW's rounds live under Weapons/Magazines and the RPG's under Weapons/Ammo, so a
	//! path test packs two launchers' rockets by opposite rules for a filesystem reason. An
	//! unreadable prefab keeps the path answer rather than being declared not-a-magazine; cached.
	static bool StacksTogether(ResourceName item)
	{
		if (!RK29_KitCompose.PrefabReadable(item))
			return !("" + item).Contains("/Magazines/");

		return !RK29_KitCompose.IsMagazine(item);
	}

	//------------------------------------------------------------------------------------------------
	//! Outermost first, to pick between competing mounts: what hangs on the rig is visible and
	//! reachable, what sits inside a jacket is neither.
	protected static int LayerRank(string kind)
	{
		if (kind == KIND_RIG)
			return 0;
		if (kind == KIND_PACK)
			return 1;
		if (kind == KIND_UNIFORM)
			return 2;
		if (kind == KIND_TROUSER)
			return 3;
		return 4;
	}

	//------------------------------------------------------------------------------------------------
	//! How well a container answers an authored preference list. A token matches a container kind, a
	//! named slot (FlashlightSlot, Etool), or any part of the container's own name. Lower is better;
	//! unlisted containers rank last but stay usable.
	protected static int PreferenceRank(array<string> wanted, string containerKey, string kind)
	{
		if (!wanted)
			return PREF_UNLISTED;

		for (int i = 0, n = wanted.Count(); i < n; i++)
		{
			string token = wanted[i];
			if (token == "")
				continue;
			if (token == kind)
				return i;

			// "owner/slot" pins both halves without depending on the ordinal in the key, so
			// "suspenders/FlashlightSlot" means that mount and not the jacket's
			array<string> parts = {};
			token.Split("/", parts, true);

			bool all = true;
			foreach (string part : parts)
			{
				if (part != "" && !containerKey.Contains(part))
				{
					all = false;
					break;
				}
			}
			if (all)
				return i;
		}
		return PREF_UNLISTED;
	}

	//------------------------------------------------------------------------------------------------
	//! Last resort before dropping: an item that fits nowhere may still fit once something smaller
	//! vacates a container it did not need. Only a container's own slots are candidates - GetAll
	//! recurses into pouches hung on a vest, and pulling an item out of one to "put it back" in the
	//! vest is a relocation nobody asked for.
	protected static int EvictAndPlace(SCR_InventoryStorageManagerComponent manager, notnull RK29_PlacementState st, int idx)
	{
		foreach (int c : st.m_aEligible[idx])
		{
			array<IEntity> occupants = {};
			st.m_aContainers[c].GetAll(occupants, false);
			foreach (IEntity occupant : occupants)
			{
				if (occupant && TryRelocate(manager, st, idx, c, occupant))
					return c;
			}
		}
		return -1;
	}

	//------------------------------------------------------------------------------------------------
	//! Take one occupant out of container `c` and see whether that made room for item `idx`. True
	//! only when it did; an occupant that did not help goes back where it was, or the kit lands with
	//! its bandages in the ruck for an item that was dropped anyway. Only a container's own slots
	//! are candidates - GetAll recurses into pouches hung on a vest, and pulling an item out of one
	//! to "put it back" in the vest is a relocation nobody asked for.
	//!
	//! The occupant is re-issued, never moved: on the authority manager.TryInsertItemInStorage
	//! answers that the order was accepted while the item is still in `c` when the next line asks,
	//! so a trial move there proves nothing. A delete and a spawn both land in the frame that asks
	//! for them, which is what MakeRoomByRank already relies on. Do not put a move back; no state
	//! is at stake, every item this pass relocates was spawned by it.
	//!
	//! Only the first destination that will take the occupant is tried: the room freed in `c` is the
	//! occupant's own size whatever takes it, so no other destination can answer differently.
	protected static bool TryRelocate(SCR_InventoryStorageManagerComponent manager, notnull RK29_PlacementState st, int idx, int c, notnull IEntity occupant)
	{
		int homeSlot = st.m_aSlotIds[c];
		if (homeSlot != -1)
		{
			InventoryItemComponent occupantItem = InventoryItemComponent.Cast(
				occupant.FindComponent(InventoryItemComponent));
			if (occupantItem && occupantItem.GetParentSlot())
				homeSlot = occupantItem.GetParentSlot().GetID();
		}

		// re-issuing needs the prefab, and an occupant that cannot name one must not be deleted
		ResourceName prefab = RK29_PrefabName.Of(occupant);
		if (prefab == ResourceName.Empty)
			return false;

		int moved = st.m_aSpawned.Find(occupant);
		// this walk is not eligibility-filtered, so it must honour the cargo-only rule itself
		bool cargoOnly = moved != -1 && st.m_aCargoOnly[moved];

		for (int d = 0, n = st.m_aContainers.Count(); d < n; d++)
		{
			if (d == c || (cargoOnly && st.m_aSlotIds[d] != -1))
				continue;
			if (!RK29_StorageFit.CanTakeItem(occupant, st.m_aContainers[d], st.m_aSlotIds[d]))
				continue;

			RK29_DressPass.ForceDelete(manager, occupant);

			if (RK29_StorageFit.CanTake(st.m_aItems[idx], st.m_aContainers[c], st.m_aSlotIds[c])
				&& Reissue(manager, st, moved, prefab, d, st.m_aSlotIds[d]))
			{
				RK29_Log.Trace("[RK29] evicted " + FilePath.StripPath("" + prefab)
					+ " to make room for " + FilePath.StripPath("" + st.m_aItems[idx]));
				return true;
			}

			// it did not help, or the destination refused it after all: back where it came from. An
			// occupant neither home nor away is handed to the displaced retry rather than lost - that
			// pass is the kit's own last chance, and failing it the item is reported as a drop.
			if (!Reissue(manager, st, moved, prefab, c, homeSlot))
			{
				RK29_DressPass.Note(string.Format("[RK29] eviction undo failed - %1 is off the body",
					FilePath.StripPath("" + prefab)), LogLevel.WARNING);
				if (moved != -1)
				{
					st.m_aPlaced[moved] = false;
					st.m_aHome[moved] = -1;
					st.m_aSpawned[moved] = null;
					if (!st.m_aDisplaced.Contains(moved))
						st.m_aDisplaced.Insert(moved);
				}
			}
			return false;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! A relocated occupant, spawned fresh into container `at` and recorded as the state's entity
	//! for `moved` - the old one is deleted, so a state that kept pointing at it would hand
	//! PickVictim a corpse. False when the container refused it after all.
	protected static bool Reissue(notnull SCR_InventoryStorageManagerComponent manager,
		notnull RK29_PlacementState st, int moved, ResourceName prefab, int at, int slotId)
	{
		IEntity fresh;
		if (!RK29_DressPass.SpawnInto(manager, prefab, st.m_aContainers[at], slotId, fresh))
			return false;

		if (moved == -1)
			return true;

		// the manager's callback answers through replication, which a preview body has none of
		if (!fresh)
			fresh = NewestItemIn(st.m_aContainers[at], prefab, st.m_aSpawned);

		st.m_aPlaced[moved] = true;
		st.m_aSpawned[moved] = fresh;
		st.m_aHome[moved] = at;
		return true;
	}
}
