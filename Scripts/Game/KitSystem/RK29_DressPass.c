//------------------------------------------------------------------------------------------------
//! The only code that knows a dress has two routes: a real body goes through the storage manager, a preview
//! body is written directly. Spawning, seating, deleting and noting all pass through here.
//------------------------------------------------------------------------------------------------
class RK29_DressPass
{
	//! Whether the running placement pass is a preview one and should say nothing. Written at the
	//! top of Place and never restored: Place is synchronous and every caller states its own `quiet`.
	//! Only code reached from inside Place may narrate through Note. A helper callable from outside
	//! it - SeatFor, DecideSeatAt, HasAttachment, OpticsSeatByType - would read whatever the last
	//! pass left here, so those must Print or RK29_Log.Trace, never Note.
	static bool s_bQuiet;

	//! Whether the running pass places into storage slots directly instead of through the inventory
	//! manager. Written at the top of Place beside s_bQuiet, same lifetime, same rule.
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
	static bool s_bLocal;

	// ============================================================================ placement route

	//------------------------------------------------------------------------------------------------
	//! Spawn `prefab` into `storage` at `slotId` (-1 = anywhere the storage will take it) through
	//! whichever route this pass runs on, handing back the entity when it can be known. The manager
	//! route answers the entity through its callback, which only fires where replication exists -
	//! a caller that needs the entity regardless asks the storage afterwards (NewestItemIn, or the
	//! slot by id). The local route always knows it.
	static bool SpawnInto(notnull SCR_InventoryStorageManagerComponent manager, ResourceName prefab,
		BaseInventoryStorageComponent storage, int slotId, out IEntity outSpawned)
	{
		outSpawned = null;

		if (!s_bLocal)
		{
			SCR_AITakeItemFromArsenal_InventoryCallback cb = new SCR_AITakeItemFromArsenal_InventoryCallback();
			if (!manager.TrySpawnPrefabToStorage(prefab, storage, slotId, cb: cb))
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
	//! own insertion does - see s_bLocal.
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
	//! One line of the pass's narration, or nothing when the pass is a preview. Every Print inside
	//! Place's reach goes through here; RK29_Log.Trace lines do not - they have their own switch.
	static void Note(string message, LogLevel level)
	{
		if (s_bQuiet)
			return;

		Print(message, level);
	}

	// ============================================================================ strip

	//------------------------------------------------------------------------------------------------
	//! Off the body for good, however the storage manager feels about it. TryDeleteItem answers false
	//! often enough - an item in a slot the manager does not own, a preview body with no replication
	//! - that every strip needs the second route: detach first, because a seat still holding a freed
	//! entity reads as occupied to the next insert. `known` is the seat when the caller has it.
	static void ForceDelete(notnull SCR_InventoryStorageManagerComponent manager, notnull IEntity victim, InventoryStorageSlot known = null)
	{
		InventoryStorageSlot seat = SeatOf(victim, known);

		// never asked on the local route: on a client it answers true for a request the server will
		// never see, and the victim stays standing. The storage's own removal runs instead, so its
		// slot list and weight tally let go before the entity does.
		if (s_bLocal)
			UnseatLocal(victim);
		else if (RemoveThenDelete(manager, victim, seat) || manager.TryDeleteItem(victim))
			return;

		if (seat && seat.GetAttachedEntity() == victim)
			seat.DetachEntity();

		SCR_EntityHelper.DeleteEntityAndChildren(victim);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool RemoveThenDelete(notnull SCR_InventoryStorageManagerComponent manager,
		notnull IEntity victim, InventoryStorageSlot seat)
	{
		if (!seat)
			return false;

		BaseInventoryStorageComponent storage = seat.GetStorage();
		if (!UniversalInventoryStorageComponent.Cast(storage)
			|| storage.GetOwner() == manager.GetOwner()
			|| !manager.TryRemoveItemFromStorage(victim, storage))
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
	//! The tail both collect-then-delete passes end in. They collect first because universal storages
	//! reshuffle their slot list on removal, so deleting while indexing skips survivors (log-proven:
	//! one item stripped per pouch, the rest left to duplicate). `doomedSlots` is index-aligned with
	//! `doomed`; a victim a container already took reads non-null until end of frame, hence IsDeleted.
	static void DrainDoomed(notnull SCR_InventoryStorageManagerComponent manager, notnull array<IEntity> doomed, notnull array<InventoryStorageSlot> doomedSlots)
	{
		for (int d = 0, dn = doomed.Count(); d < dn; d++)
		{
			IEntity victim = doomed[d];
			if (!victim || victim.IsDeleted())
				continue;

			ForceDelete(manager, victim, doomedSlots[d]);
		}
	}
}
