//------------------------------------------------------------------------------------------------
//! Packs what a kit carries into the clothes and rigs it wears.
//!
//! Items go in most constrained first, ties to the physically largest: the order is geometry, never
//! importance. An item takes the best place that has room; else one thing in its way moves to another
//! place; else something less important comes out, and gets one more try at the end without the right
//! to displace. Only then is it a drop - unless a weapon slot the kit left empty can hold a weapon.
//------------------------------------------------------------------------------------------------
class RK29_CargoPlanner
{
	//! Above this many of one item, "keep the stack together" stops outranking where the item is
	//! supposed to live. Ammo is meant to be distributed; consumables are not.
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
		// one grenade rides the throwable slot instead of cargo, which frees a pouch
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
	//! What counts as a place is IsCargoStorage, shared with the strip that empties them.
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

			// The Lifchik GL vest's grenade belt carries a storage the manager never registers: it
			// accepts anything, shows nothing, and what spawns into it is gone by the next frame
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

			// named typed slots (the ALICE flashlight strap, a scabbard mount), never a bag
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
	//! Highest engine storage priority first, body order among equals. Pressing R walks the body the
	//! same way and takes the first magazine that fits, so filling in this order leaves the magazines
	//! listed last - the tracers - where the reload reaches them last.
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
	//! The five names are the body prefab's dress slots, as the kit authors them; a slot spelt any
	//! other way degrades to OTHER, which costs the container its preference, not its use.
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
	//! A container inherits the kind of the garment it hangs on, so preferences can be written the
	//! way people say them ("bandages in the uniform") instead of by filename.
	protected static string KindOfContainer(notnull BaseInventoryStorageComponent storage,
		notnull map<string, string> garmentKind)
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
		return RK29_CargoPlace.KIND_OTHER;
	}

	//------------------------------------------------------------------------------------------------
	//! Every copy the kit carries but the one already in the throwable slot, and where each could go.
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
	//! How many different items each place takes: one means a dedicated home, none means dead weight.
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

		// the body is in its final shape now
		foreach (RK29_CargoItem again : m_aDisplaced)
		{
			if (!again.m_Home && !PlaceOne(again, false))
				Drop(again, "dropped (gave way)");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Ranking the order by importance instead was tried and is exactly wrong: the fattest items are
	//! authored last, and last in on a fragmented body is never in.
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
	//! Puts the largest weapon among the cargo in a weapon slot the kit left empty, while anything is
	//! dropped: what it leaves behind may hold what was.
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
	//! False means it goes nowhere.
	protected bool PlaceOne(notnull RK29_CargoItem item, bool mayDisplace)
	{
		RK29_CargoPlace chosen = ChoosePlace(item);
		if (!chosen)
			chosen = MoveOneAside(item);

		// Victims come from one place while it has any: room only adds up inside a single container,
		// so a frag out of a pouch and a smoke out of the pack free two halves that fit nothing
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
	//! The manager answers with the entity through replication, which a preview body has none of; the
	//! place is searched for it then.
	protected void Settle(notnull RK29_CargoItem item, notnull RK29_CargoPlace place, ResourceName prefab,
		IEntity spawned)
	{
		if (!spawned)
			spawned = NewestIn(place, prefab);
		item.m_Entity = spawned;
		item.m_Home = place;
	}

	//------------------------------------------------------------------------------------------------
	//! The copy no item accounts for yet. From the back, where the newest arrival sits.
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
	//! What gives way to `item`: something strictly less important in a place it could use, the least
	//! important first, then the last one in, so a stack is eaten from its tail.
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
	//! The best place with room for the item right now. ScoreOf has the rules; a full tie goes to the
	//! earlier place.
	protected RK29_CargoPlace ChoosePlace(notnull RK29_CargoItem item)
	{
		if (item.m_aFits.IsEmpty())
			return null;

		// how much of this item is still to come - a stack would rather live in one place
		int remaining = 0;
		foreach (RK29_CargoItem other : m_aItems)
		{
			if (!other.m_Home && other.m_sPrefab == item.m_sPrefab)
				remaining++;
		}
		bool stacks = StacksTogether(item.m_sPrefab);

		// a stack not started yet leans to the first place
		RK29_CargoPlace home = m_mStackHome.Get(item.m_sPrefab);
		if (!home)
			home = m_aPlaces[0];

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
	//! Strongest rule first; lower wins each in turn.
	protected array<int> ScoreOf(notnull RK29_CargoItem item, notnull RK29_CargoPlace place,
		notnull RK29_CargoPlace home, bool stacks, int remaining)
	{
		// never strand a scarce item. A scarce one takes what it needs, or belt boxes would step aside
		// for each other and end up in the pack
		int inTheWay = 0;
		if (!item.IsScarce())
		{
			foreach (RK29_CargoItem other : m_aItems)
			{
				if (other != item && !other.m_Home && other.IsScarce() && other.m_aFits.Contains(place))
					inTheWay++;
			}
		}

		// a mount is free capacity, not a matter of taste; between two, the outer layer wins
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

		// join the rest of the stack
		int cohesion = 1;
		if (stacks && home == place)
			cohesion = 0;

		// start a small stack where all of it fits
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
	//! Whether a stack of this item wants to live in one container. Magazines are the one class whose
	//! order survives the apply: pressing R walks the body by storage priority and loads the first
	//! compatible magazine, so cohesion would let a small last-declared stack (the two tracers) claim
	//! a fresh high-priority pouch and be first up the spout. Medical and gadgets still stack.
	//! "Is this a magazine" is asked of the prefab (RK29_MagazineFacts.IsMagazine), never of where it is
	//! filed: the SMAW's rounds live under Weapons/Magazines and the RPG's under Weapons/Ammo, so a
	//! path test packs two launchers' rockets by opposite rules for a filesystem reason. An
	//! unreadable prefab keeps the path answer rather than being declared not-a-magazine; cached.
	static bool StacksTogether(ResourceName item)
	{
		if (!RK29_Prefabs.PrefabReadable(item))
			return !("" + item).Contains("/Magazines/");

		return !RK29_MagazineFacts.IsMagazine(item);
	}

	//------------------------------------------------------------------------------------------------
	//! Before anything gives way: an item that fits nowhere may still fit once something smaller
	//! leaves a place it did not need. Only what sits in the place itself is asked, never what is in a
	//! pouch hung on it: putting that "back" in the vest is a move nobody asked for.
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
	//! True only when moving the occupant made room for the item; one that did not help goes back, or
	//! the kit lands with its bandages in the ruck for an item that was dropped anyway.
	//!
	//! The occupant is re-issued, never moved: on the authority manager.TryInsertItemInStorage
	//! answers that the order was accepted while the item is still in its place when the next line
	//! asks, so a trial move there proves nothing. A delete and a spawn both land in the frame that
	//! asks for them. No state is at stake, every item here was spawned by this pass.
	//!
	//! Only the first place that will take the occupant is tried: the room freed is the occupant's
	//! own size whatever takes it, so no other can answer differently.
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

		// re-issuing needs the prefab, and an occupant that cannot name one must not be deleted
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

			// neither away nor back home: left to the last retry rather than lost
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
