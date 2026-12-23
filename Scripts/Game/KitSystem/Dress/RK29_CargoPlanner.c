//------------------------------------------------------------------------------------------------
//! Packs what a kit carries into the clothes and rigs it wears. Items with the fewest places go first, then
//! the largest. One that finds no room has something moved aside for it, then displaces something less
//! important, which gets one more try at the end.
//------------------------------------------------------------------------------------------------
class RK29_CargoPlanner
{
	//! The largest stack that looks for a place with room for all of it.
	protected static const int COHESION_MAX_STACK = 3;

	protected RK29_DressPass m_Pass;
	protected ref array<ref RK29_CargoPlace> m_aPlaces = {};    // best first
	protected ref array<ref RK29_CargoItem> m_aItems = {};
	protected ref array<RK29_CargoItem> m_aDisplaced = {};      // gave way, tried once more at the end
	protected ref map<ResourceName, RK29_CargoPlace> m_mStackHome = new map<ResourceName, RK29_CargoPlace>();
	protected int m_iPlacedCount;

	//------------------------------------------------------------------------------------------------
	void RK29_CargoPlanner(notnull RK29_DressPass pass)
	{
		m_Pass = pass;
	}

	//------------------------------------------------------------------------------------------------
	//! What fits nowhere lands in the pass's m_aDropped.
	static void DressItems(notnull RK29_DressPass pass)
	{
		ResourceName primed = RK29_WeaponPass.PrimeGrenadeSlot(pass);

		RK29_CargoPlanner planner = new RK29_CargoPlanner(pass);
		planner.CollectPlaces();
		planner.CollectItems(primed);
		planner.PlaceAll();
		planner.HoldOverflowInWeaponSlots();

		if (!pass.m_aDropped.IsEmpty())
			pass.Note(string.Format("[RK29] %1 item(s) did not fit and were dropped",
				pass.m_aDropped.Count()), LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectPlaces()
	{
		map<string, string> garmentKind = new map<string, string>();
		foreach (string slotName, ResourceName garment : m_Pass.m_Kit.m_mClothing)
			garmentKind.Set(FilePath.StripPath("" + garment), KindOfDressSlot(slotName));

		array<BaseInventoryStorageComponent> all = {};
		RK29_BodyStorages.CollectBodyStorages(m_Pass.m_Body, all);

		array<BaseInventoryStorageComponent> managed = {};
		m_Pass.m_Manager.GetStorages(managed);

		map<string, int> seen = new map<string, int>();
		foreach (BaseInventoryStorageComponent storage : all)
		{
			if (!RK29_BodyStorages.IsCargoStorage(storage, m_Pass.m_Body))
				continue;

			// the Lifchik GL vest's grenade belt has a storage the manager never registers: it accepts
			// anything, and what spawns into it is gone by the next frame
			if (!managed.Contains(storage))
			{
				RK29_Log.Trace("[RK29] container skipped - not managed by the inventory: "
					+ RK29_PrefabName.OwnerFileOf(storage));
				continue;
			}

			string owner = RK29_PrefabName.OwnerFileOf(storage);
			int ordinal = 0;
			seen.Find(owner, ordinal);
			seen.Set(owner, ordinal + 1);
			string key = owner + "#" + ordinal.ToString();
			string kind = KindOfContainer(storage, garmentKind);

			if (!EquipmentStorageComponent.Cast(storage))
			{
				AddPlace(new RK29_CargoPlace(storage, key, kind));
				continue;
			}

			// typed slots (the ALICE flashlight strap, a scabbard mount) are each a place of their own
			for (int s = 0, sn = storage.GetSlotsCount(); s < sn; s++)
			{
				InventoryStorageSlot mount = storage.GetSlot(s);
				if (mount)
					AddPlace(new RK29_CargoPlace(storage, key, kind, mount));
			}
		}

		foreach (int i, RK29_CargoPlace place : m_aPlaces)
			RK29_Log.Trace(string.Format("[RK29] container %1 priority=%2 %3", i, place.m_iPriority, place.m_sKey));
	}

	//------------------------------------------------------------------------------------------------
	//! Highest engine storage priority first. A reload walks the body the same way and takes the first
	//! magazine that fits, so this leaves the magazines listed last, the tracers, for last.
	protected void AddPlace(notnull RK29_CargoPlace place)
	{
		for (int i = 0, n = m_aPlaces.Count(); i < n; i++)
		{
			if (place.m_iPriority > m_aPlaces[i].m_iPriority)
			{
				m_aPlaces.InsertAt(place, i);
				return;
			}
		}
		m_aPlaces.Insert(place);
	}

	//------------------------------------------------------------------------------------------------
	//! These are the body prefab's slot names. Any other spelling becomes OTHER, which costs the container
	//! its preference, not its use.
	protected static string KindOfDressSlot(string slotName)
	{
		if (slotName == "Vest" || slotName == "ArmoredVest")
			return RK29_CargoPlace.KIND_RIG;
		if (slotName == "Back")
			return RK29_CargoPlace.KIND_PACK;
		if (slotName == "Pants")
			return RK29_CargoPlace.KIND_TROUSER;
		if (slotName == "Jacket")
			return RK29_CargoPlace.KIND_UNIFORM;
		return RK29_CargoPlace.KIND_OTHER;
	}

	//------------------------------------------------------------------------------------------------
	protected static string KindOfContainer(notnull BaseInventoryStorageComponent storage,
		notnull map<string, string> garmentKind)
	{
		// climb by storage, not by entity parent: everything worn is parented to the character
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
		return RK29_CargoPlace.KIND_OTHER;
	}

	//------------------------------------------------------------------------------------------------
	//! Every copy the kit carries, except the one already in the throwable slot.
	protected void CollectItems(ResourceName primed)
	{
		bool primedSkipped = primed == ResourceName.Empty;
		foreach (RK29_KitItemBatch batch : m_Pass.m_Kit.m_aItems)
		{
			foreach (ResourceName prefab : batch.m_aPrefabs)
			{
				if (!primedSkipped && prefab == primed)
				{
					primedSkipped = true;
					continue;
				}

				RK29_CargoItem item = new RK29_CargoItem(prefab, batch);
				foreach (RK29_CargoPlace place : m_aPlaces)
				{
					if (item.MayUse(place) && place.Takes(prefab))
						item.m_aFits.Insert(place);
				}
				m_aItems.Insert(item);
			}
		}

		if (RK29_Log.s_bVerbose)
			TraceHomes();
	}

	//------------------------------------------------------------------------------------------------
	protected void TraceHomes()
	{
		foreach (RK29_CargoPlace place : m_aPlaces)
		{
			array<ResourceName> distinct = {};
			foreach (RK29_CargoItem item : m_aItems)
			{
				if (item.m_aFits.Contains(place) && !distinct.Contains(item.m_sPrefab))
					distinct.Insert(item.m_sPrefab);
			}
			RK29_Log.Trace(string.Format("[RK29] container %1 [%2] slot=%3 accepts=%4", place.m_sKey,
				place.m_sKind, place.m_iSlot, distinct.Count()));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void PlaceAll()
	{
		array<RK29_CargoItem> order = {};
		foreach (RK29_CargoItem item : m_aItems)
			InsertInOrder(order, item);

		foreach (RK29_CargoItem next : order)
		{
			if (!PlaceOne(next, true))
				Drop(next, "dropped");
		}

		foreach (RK29_CargoItem again : m_aDisplaced)
		{
			if (!again.m_Home && !PlaceOne(again, false))
				Drop(again, "dropped (gave way)");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Do not order by importance: the largest items are listed last, when no place has room for them.
	protected static void InsertInOrder(notnull array<RK29_CargoItem> order, notnull RK29_CargoItem item)
	{
		for (int i = 0, n = order.Count(); i < n; i++)
		{
			if (item.GoesBefore(order[i]))
			{
				order.InsertAt(item, i);
				return;
			}
		}
		order.Insert(item);
	}

	//------------------------------------------------------------------------------------------------
	protected void Drop(notnull RK29_CargoItem item, string how)
	{
		m_Pass.m_aDropped.Insert(item.m_sPrefab);
		m_Pass.Note(string.Format("[RK29] %1: %2", how, item.m_sPrefab), LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! Puts cargo weapons, the largest first, into weapon slots the kit left empty, while anything is
	//! dropped: the room they leave may take it.
	protected void HoldOverflowInWeaponSlots()
	{
		if (!m_Pass.m_Weapons || m_Pass.m_aDropped.IsEmpty())
			return;

		array<int> claimed = {};
		foreach (int used, ResourceName weapon : m_Pass.m_Kit.m_mWeapons)
			claimed.Insert(used);

		while (!m_Pass.m_aDropped.IsEmpty())
		{
			RK29_CargoItem best = null;
			int bestSlot = -1;
			foreach (RK29_CargoItem item : m_aItems)
			{
				if (item.m_bInWeaponSlot)
					continue;

				int slot = RK29_GunFacts.FreeWeaponSlot(
					RK29_GunFacts.WeaponSlotTypeOf(item.m_sPrefab), claimed);
				if (slot < 0 || (best && !item.HoldsBetterThan(best)))
					continue;

				best = item;
				bestSlot = slot;
			}
			if (!best)
				return;

			claimed.Insert(bestSlot);
			if (!m_Pass.SpawnInto(best.m_sPrefab, m_Pass.m_Weapons, bestSlot))
				continue;

			best.m_bInWeaponSlot = true;
			if (!best.m_Home)
			{
				m_Pass.m_aDropped.RemoveItemOrdered(best.m_sPrefab);
				continue;
			}

			TakeOut(best);
			RetryDropped();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void RetryDropped()
	{
		array<RK29_CargoItem> dropped = {};
		foreach (RK29_CargoItem item : m_aItems)
		{
			if (!item.m_Home && !item.m_bInWeaponSlot)
				dropped.Insert(item);
		}

		int displacedBefore = m_aDisplaced.Count();
		foreach (RK29_CargoItem again : dropped)
		{
			if (PlaceOne(again, false))
				m_Pass.m_aDropped.RemoveItemOrdered(again.m_sPrefab);
		}

		for (int d = displacedBefore, dn = m_aDisplaced.Count(); d < dn; d++)
		{
			RK29_CargoItem lost = m_aDisplaced[d];
			if (lost.m_Home || lost.m_bInWeaponSlot || dropped.Contains(lost))
				continue;
			if (!PlaceOne(lost, false))
				m_Pass.m_aDropped.Insert(lost.m_sPrefab);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool PlaceOne(notnull RK29_CargoItem item, bool mayDisplace)
	{
		RK29_CargoPlace chosen = ChoosePlace(item);
		if (!chosen)
			chosen = MoveOneAside(item);

		// take from one place while it has anything to give: room in two containers does not add up
		RK29_CargoPlace roomIn;
		while (!chosen && mayDisplace)
		{
			RK29_CargoItem victim = PickVictim(item, roomIn);
			if (!victim && roomIn)
				victim = PickVictim(item, null);
			if (!victim)
				break;

			RK29_CargoPlace from = victim.m_Home;
			TakeOut(victim);
			RK29_Log.Trace("[RK29] gave way: " + FilePath.StripPath("" + victim.m_sPrefab) + " (rank "
				+ victim.m_Batch.m_iKeepRank.ToString() + ") out of " + from.m_sKey + " for "
				+ FilePath.StripPath("" + item.m_sPrefab) + " (rank " + item.m_Batch.m_iKeepRank.ToString() + ")");
			roomIn = from;
			m_aDisplaced.Insert(victim);
			chosen = ChoosePlace(item);
		}

		if (!chosen)
			return false;

		IEntity spawned;
		if (!m_Pass.SpawnInto(item.m_sPrefab, chosen.m_Storage, chosen.m_iSlot, spawned))
		{
			m_Pass.Note(string.Format("[RK29] insert refused: %1 -> %2", item.m_sPrefab, chosen.m_sKey),
				LogLevel.WARNING);
			return false;
		}

		Settle(item, chosen, item.m_sPrefab, spawned);
		item.m_iPlacedAs = m_iPlacedCount;
		m_iPlacedCount++;
		m_mStackHome.Set(item.m_sPrefab, chosen);
		RK29_Log.Trace("[RK29] placed: " + FilePath.StripPath("" + item.m_sPrefab) + " -> " + chosen.m_sKey);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A spawn through the manager may not return its entity (RK29_DressPass.SpawnInto); look for it then.
	protected void Settle(notnull RK29_CargoItem item, notnull RK29_CargoPlace place, ResourceName prefab,
		IEntity spawned)
	{
		if (!spawned)
			spawned = NewestIn(place, prefab);
		item.m_Entity = spawned;
		item.m_Home = place;
	}

	//------------------------------------------------------------------------------------------------
	//! The copy no item accounts for yet, searched from the back, where the newest one sits.
	protected IEntity NewestIn(notnull RK29_CargoPlace place, ResourceName prefab)
	{
		array<IEntity> held = {};
		place.m_Storage.GetAll(held, false);   // its own slots, not what sits in pouches hung on it
		for (int i = held.Count() - 1; i >= 0; i--)
		{
			IEntity e = held[i];
			if (e && !ItemOf(e) && RK29_PrefabName.Of(e) == prefab)
				return e;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected RK29_CargoItem ItemOf(notnull IEntity entity)
	{
		foreach (RK29_CargoItem item : m_aItems)
		{
			if (item.m_Entity == entity)
				return item;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeOut(notnull RK29_CargoItem item)
	{
		RK29_CargoPlace from = item.m_Home;
		if (item.m_Entity)
			m_Pass.ForceDelete(item.m_Entity);

		item.m_Home = null;
		item.m_Entity = null;
		item.m_iPlacedAs = -1;

		// a stack whose last copy just left must not keep steering copies there
		if (m_mStackHome.Get(item.m_sPrefab) != from)
			return;
		foreach (RK29_CargoItem other : m_aItems)
		{
			if (other.m_Home == from && other.m_sPrefab == item.m_sPrefab)
				return;
		}
		m_mStackHome.Remove(item.m_sPrefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Something less important than `item` in a place it could use: least important first, then newest.
	protected RK29_CargoItem PickVictim(notnull RK29_CargoItem item, RK29_CargoPlace onlyIn)
	{
		RK29_CargoItem victim;
		foreach (RK29_CargoItem other : m_aItems)
		{
			int rank = other.m_Batch.m_iKeepRank;
			if (!other.m_Home || !other.m_Entity || rank <= item.m_Batch.m_iKeepRank)
				continue;
			if ((onlyIn && other.m_Home != onlyIn) || !item.m_aFits.Contains(other.m_Home))
				continue;
			if (!victim || rank > victim.m_Batch.m_iKeepRank
				|| (rank == victim.m_Batch.m_iKeepRank && other.m_iPlacedAs > victim.m_iPlacedAs))
				victim = other;
		}
		return victim;
	}

	//------------------------------------------------------------------------------------------------
	protected RK29_CargoPlace ChoosePlace(notnull RK29_CargoItem item)
	{
		if (item.m_aFits.IsEmpty())
			return null;

		int remaining = 0;
		foreach (RK29_CargoItem other : m_aItems)
		{
			if (!other.m_Home && other.m_sPrefab == item.m_sPrefab)
				remaining++;
		}
		bool stacks = StacksTogether(item.m_sPrefab);

		RK29_CargoPlace home = m_mStackHome.Get(item.m_sPrefab);

		RK29_CargoPlace best;
		array<int> bestScore = {};
		foreach (RK29_CargoPlace place : item.m_aFits)
		{
			if (!place.Takes(item.m_sPrefab))
				continue;

			array<int> score = ScoreOf(item, place, home, stacks, remaining);
			if (!best || IsLower(score, bestScore))
			{
				best = place;
				bestScore = score;
			}
		}
		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Strongest rule first; lower wins each in turn. `home` is where the item's other copies went, null for the
	//! first one.
	protected array<int> ScoreOf(notnull RK29_CargoItem item, notnull RK29_CargoPlace place,
		RK29_CargoPlace home, bool stacks, int remaining)
	{
		// leave scarce items their places. A scarce one ignores this, or belt boxes would step aside for each
		// other and end up in the pack
		int inTheWay = 0;
		if (!item.IsScarce())
		{
			foreach (RK29_CargoItem other : m_aItems)
			{
				if (other != item && !other.m_Home && other.IsScarce() && other.m_aFits.Contains(place))
					inTheWay++;
			}
		}

		// a mount costs no cargo volume; between two, the outer one wins
		int tier = 0;
		int listed = 0;
		int detail = place.LayerRank();
		if (!place.IsMount())
		{
			tier = 1;
			detail = place.PreferenceRank(item.m_Batch.m_aPreferred);
			if (detail >= RK29_CargoPlace.UNLISTED)
				listed = 1;
		}

		int cohesion = 1;
		if (stacks && home == place)
			cohesion = 0;

		int whole = 1;
		if (stacks && remaining <= COHESION_MAX_STACK
			&& place.m_Storage.GetEstimatedCountFitForResource(item.m_sPrefab) >= remaining)
			whole = 0;

		array<int> score = { inTheWay, tier, listed, cohesion, whole, detail };
		return score;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsLower(notnull array<int> score, notnull array<int> than)
	{
		for (int i = 0, n = score.Count(); i < n; i++)
		{
			if (score[i] != than[i])
				return score[i] < than[i];
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Everything but magazines: a reload takes the first one that fits, by storage priority, so a small
	//! stack listed last (the two tracers) could claim a high-priority pouch and be loaded first. For an
	//! unreadable prefab the folder decides.
	protected static bool StacksTogether(ResourceName item)
	{
		if (!RK29_Prefabs.PrefabReadable(item))
			return !("" + item).Contains("/Magazines/");

		return !RK29_MagazineFacts.IsMagazine(item);
	}

	//------------------------------------------------------------------------------------------------
	//! Moves one thing out of the way that did not need this place. Only what sits in the place itself is
	//! tried, not what is in a pouch hung on it.
	protected RK29_CargoPlace MoveOneAside(notnull RK29_CargoItem item)
	{
		foreach (RK29_CargoPlace place : item.m_aFits)
		{
			array<IEntity> occupants = {};
			place.m_Storage.GetAll(occupants, false);
			foreach (IEntity occupant : occupants)
			{
				if (occupant && TryMoveAside(item, place, occupant))
					return place;
			}
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! True only when moving the occupant made room; else it goes back. It is deleted and spawned again,
	//! never moved: on the server TryInsertItemInStorage only says the order was accepted, and the item is
	//! still in place when the next line asks. Only the first place that takes it is tried, because the room
	//! it frees is the same wherever it goes.
	protected bool TryMoveAside(notnull RK29_CargoItem item, notnull RK29_CargoPlace place, notnull IEntity occupant)
	{
		int homeSlot = place.m_iSlot;
		if (place.IsMount())
		{
			InventoryItemComponent occupantItem = InventoryItemComponent.Cast(
				occupant.FindComponent(InventoryItemComponent));
			if (occupantItem && occupantItem.GetParentSlot())
				homeSlot = occupantItem.GetParentSlot().GetID();
		}

		// without a prefab name it could not be spawned again, so it must not be deleted
		ResourceName prefab = RK29_PrefabName.Of(occupant);
		if (prefab == ResourceName.Empty)
			return false;

		RK29_CargoItem moved = ItemOf(occupant);
		foreach (RK29_CargoPlace other : m_aPlaces)
		{
			if (other == place || (moved && !moved.MayUse(other)))
				continue;
			if (!RK29_StorageFit.CanTakeItem(occupant, other.m_Storage, other.m_iSlot))
				continue;

			m_Pass.ForceDelete(occupant);
			if (place.Takes(item.m_sPrefab) && Reissue(moved, prefab, other, other.m_iSlot))
			{
				RK29_Log.Trace("[RK29] evicted " + FilePath.StripPath("" + prefab)
					+ " to make room for " + FilePath.StripPath("" + item.m_sPrefab));
				return true;
			}

			// neither moved nor put back: leave it to the last retry
			if (!Reissue(moved, prefab, place, homeSlot))
			{
				m_Pass.Note(string.Format("[RK29] eviction undo failed - %1 is off the body",
					FilePath.StripPath("" + prefab)), LogLevel.WARNING);
				if (moved)
				{
					moved.m_Home = null;
					moved.m_Entity = null;
					if (!m_aDisplaced.Contains(moved))
						m_aDisplaced.Insert(moved);
				}
			}
			return false;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! A moved item keeps its number and its stack's home: it did not newly arrive.
	protected bool Reissue(RK29_CargoItem moved, ResourceName prefab, notnull RK29_CargoPlace place, int slotId)
	{
		IEntity fresh;
		if (!m_Pass.SpawnInto(prefab, place.m_Storage, slotId, fresh))
			return false;
		if (moved)
			Settle(moved, place, prefab, fresh);
		return true;
	}
}
