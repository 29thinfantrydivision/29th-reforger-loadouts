//------------------------------------------------------------------------------------------------
//! One dress of one body, handed to every step of RK29_KitApply.Place. The only code that knows a dress
//! has two routes: a real body goes through the storage manager, a preview body is written directly.
//------------------------------------------------------------------------------------------------
class RK29_DressPass
{
	IEntity m_Body;
	SCR_InventoryStorageManagerComponent m_Manager;
	EquipedLoadoutStorageComponent m_Loadout;
	EquipedWeaponStorageComponent m_Weapons;
	RK29_KitStruct m_Kit;
	int m_iPlayerId;
	bool m_bQuiet;      // a preview runs on every pick, so it says nothing
	ref map<int, IEntity> m_mGuns = new map<int, IEntity>();    // weapon slot -> the gun this pass put there
	ref array<ResourceName> m_aDropped = {};

	protected ref array<IEntity> m_aDoomed = {};
	protected ref array<InventoryStorageSlot> m_aDoomedSeats = {};

	//! Whether this pass places into storage slots directly instead of through the inventory m_Manager.
	//!
	//! The manager's mutating calls (TrySpawnPrefabToStorage, TryInsertItemInStorage, TryDeleteItem)
	//! are requests to the authority, addressed by replication id: the host runs them at once, a
	//! client sends them to the server (vanilla's OnItemAdded says so, and its inventory UI refuses
	//! any storage with no RplId - SCR_InventoryStorageManagerComponent.CanUseStorageForMove). The
	//! mannequin is SpawnEntityPrefabLocal, so it has no id to address: on a client every such call
	//! answers "request sent" and dresses nothing. Hence this route, which is the one vanilla's own
	//! deploy preview takes (SCR_LoadoutPreviewComponent: SpawnEntityPrefabLocal +
	//! InventoryStorageSlot.AttachEntity). Every preview body takes it, the host's too, since it stands
	//! in the preview world. A replicated, player-controlled body must never take it - attaching past
	//! the manager writes nothing the server would replicate.
	//!
	//! Cargo seats here for real. Do not re-derive otherwise from the API surface: it says a slot
	//! cannot be created from script, which is true and beside the point, because
	//! FindSuitableSlotForItem is native and mints one on demand (probed on a peer 2026-09-07 -
	//! three magazines into an empty pouch gave slot ids 0, 1, 2, and the storage's weight walk rose
	//! 0.48 kg each time).
	//!
	//! Cargo eligibility is honest on this route without the manager: SCR_UniversalInventoryStorage
	//! Component overrides CanStoreResource/CanStoreItem with the real volume, dimension and weight
	//! checks, all of which run locally. So an over-stuffed kit drops the same items here as on the
	//! host. Only the always-true base event survives on storages that do not override it - equipment
	//! mounts - which is what MountAccepts exists for.
	//!
	//! A seat refused after eligibility passed is therefore a routing mistake in this route, and is
	//! reported as a drop like any other. Do not soften that into a weight correction on the body:
	//! it was, and it turned the one routing bug this route has ever had into a 0.45 kg discrepancy
	//! instead of the twenty-three missing items it actually was.
	bool m_bLocal;

	//------------------------------------------------------------------------------------------------
	void RK29_DressPass(notnull IEntity body, notnull RK29_KitStruct kit)
	{
		m_Body = body;
		m_Kit = kit;
		m_Manager = SCR_InventoryStorageManagerComponent.Cast(
			body.FindComponent(SCR_InventoryStorageManagerComponent));
		m_Loadout = EquipedLoadoutStorageComponent.Cast(body.FindComponent(EquipedLoadoutStorageComponent));
		m_Weapons = EquipedWeaponStorageComponent.Cast(body.FindComponent(EquipedWeaponStorageComponent));
	}

	// ============================================================================ placement route

	//------------------------------------------------------------------------------------------------
	//! Spawn `prefab` into `storage` at `slotId` (-1 = anywhere the storage will take it) through
	//! whichever route this pass runs on, handing back the entity when it can be known. The manager
	//! route answers the entity through its callback, which only fires where replication exists -
	//! a caller that needs the entity regardless asks the storage afterwards (RK29_CargoPlanner.NewestIn, or the
	//! slot by id). The local route always knows it.
	bool SpawnInto(ResourceName prefab, BaseInventoryStorageComponent storage, int slotId,
		out IEntity outSpawned = null)
	{
		outSpawned = null;

		if (!m_bLocal)
		{
			SCR_AITakeItemFromArsenal_InventoryCallback cb = new SCR_AITakeItemFromArsenal_InventoryCallback();
			if (!m_Manager.TrySpawnPrefabToStorage(prefab, storage, slotId, cb: cb))
				return false;

			outSpawned = cb.GetEntity();
			return true;
		}

		if (!storage || prefab == ResourceName.Empty)
			return false;

		// the storage's own refusal first, so it costs no entity. Not the engine's fit test - see
		// CanTake; the seat below is the real gate
		if (!storage.CanStoreResource(prefab, slotId))
			return false;

		Resource res = Resource.Load(prefab);
		if (!res.IsValid())
			return false;

		IEntity owner = storage.GetOwner();
		if (!owner)
			return false;

		IEntity item = GetGame().SpawnEntityPrefabLocal(res, owner.GetWorld());
		if (!item)
			return false;

		if (!SeatLocal(storage, item, slotId))
		{
			SCR_EntityHelper.DeleteEntityAndChildren(item);
			return false;
		}

		outSpawned = item;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts a spawned item into the seat `storage` already offers, attached the way vanilla's deploy
	//! preview attaches. No seat means the storage would have to grow one, which only the engine's
	//! own insertion does - see m_bLocal.
	protected static bool SeatLocal(notnull BaseInventoryStorageComponent storage, notnull IEntity item, int slotId)
	{
		InventoryStorageSlot slot = RK29_StorageFit.LocalSlotFor(storage, item, slotId);
		if (!slot)
			return false;

		slot.AttachEntity(item);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Takes an item out of whatever seat holds it on the local route, without deleting it.
	protected static void UnseatLocal(notnull IEntity item)
	{
		InventoryItemComponent iic = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (!iic)
			return;

		InventoryStorageSlot seat = iic.GetParentSlot();
		if (seat && seat.GetAttachedEntity() == item)
			seat.DetachEntity();
	}

	//------------------------------------------------------------------------------------------------
	void Note(string message, LogLevel level)
	{
		if (m_bQuiet)
			return;

		Print(message, level);
	}

	// ============================================================================ strip

	//------------------------------------------------------------------------------------------------
	//! Off the body for good, however the storage manager feels about it. TryDeleteItem answers false
	//! often enough - an item in a slot the manager does not own, a preview body with no replication
	//! - that every strip needs the second route: detach first, because a seat still holding a freed
	//! entity reads as occupied to the next insert. `known` is the seat when the caller has it.
	void ForceDelete(notnull IEntity victim, InventoryStorageSlot known = null)
	{
		InventoryStorageSlot seat = SeatOf(victim, known);

		// never asked on the local route: on a client it answers true for a request the server will
		// never see, and the victim stays standing. The storage's own removal runs instead, so its
		// slot list and weight tally let go before the entity does.
		if (m_bLocal)
			UnseatLocal(victim);
		else if (RemoveThenDelete(victim, seat) || m_Manager.TryDeleteItem(victim))
			return;

		if (seat && seat.GetAttachedEntity() == victim)
			seat.DetachEntity();

		SCR_EntityHelper.DeleteEntityAndChildren(victim);
	}

	//------------------------------------------------------------------------------------------------
	protected bool RemoveThenDelete(notnull IEntity victim, InventoryStorageSlot seat)
	{
		if (!seat)
			return false;

		BaseInventoryStorageComponent storage = seat.GetStorage();
		if (!UniversalInventoryStorageComponent.Cast(storage)
			|| storage.GetOwner() == m_Manager.GetOwner()
			|| !m_Manager.TryRemoveItemFromStorage(victim, storage))
			return false;

		SCR_EntityHelper.DeleteEntityAndChildren(victim);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static InventoryStorageSlot SeatOf(notnull IEntity victim, InventoryStorageSlot known)
	{
		if (known)
			return known;

		InventoryItemComponent item = InventoryItemComponent.Cast(
			victim.FindComponent(InventoryItemComponent));
		if (item)
			return item.GetParentSlot();

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Marks an occupant for DeleteDoomed. A walk over a storage only marks, because a universal
	//! storage reshuffles its slots on removal and a walk that deletes skips survivors.
	void Doom(notnull IEntity victim, notnull InventoryStorageSlot seat)
	{
		m_aDoomed.Insert(victim);
		m_aDoomedSeats.Insert(seat);
	}

	//------------------------------------------------------------------------------------------------
	void DeleteDoomed()
	{
		for (int i = 0, n = m_aDoomed.Count(); i < n; i++)
		{
			// one a container already took with it reads non-null until the end of the frame
			IEntity victim = m_aDoomed[i];
			if (victim && !victim.IsDeleted())
				ForceDelete(victim, m_aDoomedSeats[i]);
		}
		m_aDoomed.Clear();
		m_aDoomedSeats.Clear();
	}
}
