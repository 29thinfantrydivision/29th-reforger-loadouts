//------------------------------------------------------------------------------------------------
//! One dress of one body, handed to every step of RK29_KitApply.Place. Only this class knows that a real body
//! goes through the inventory manager and a preview body is written directly.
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

	//! Attach items to slots directly instead of asking the inventory manager. The manager sends the server a
	//! request by replication id, and a preview body has none: on a client every call answers yes and dresses
	//! nothing. Never set this for a replicated body, since nothing attached this way is replicated. A slot
	//! cannot be created from script, but FindSuitableSlotForItem makes one on demand, so cargo does seat.
	//! The storages check volume and weight locally, so both routes drop the same items.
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

	//------------------------------------------------------------------------------------------------
	//! slotId -1 lets the storage choose. outSpawned can be null on the manager's route although the spawn
	//! worked: its callback only fires where there is replication.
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

		// asked first because it costs no entity; the real fit test is the seat below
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
	//! A refusal here, after CanStoreResource said yes, is a fault in this route: let it count as a drop, and
	//! do not correct the body's weight for it.
	protected static bool SeatLocal(notnull BaseInventoryStorageComponent storage, notnull IEntity item, int slotId)
	{
		InventoryStorageSlot slot = RK29_StorageFit.LocalSlotFor(storage, item, slotId);
		if (!slot)
			return false;

		slot.AttachEntity(item);
		return true;
	}

	//------------------------------------------------------------------------------------------------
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

	//------------------------------------------------------------------------------------------------
	//! TryDeleteItem often answers false (a slot the manager does not own, a body with no replication), so
	//! the item is then removed by hand. Detach it first: a seat holding a deleted entity still reads as
	//! occupied. `known` is the item's seat, when the caller has it.
	void ForceDelete(notnull IEntity victim, InventoryStorageSlot known = null)
	{
		InventoryStorageSlot seat = SeatOf(victim, known);

		// never ask the manager on the local route: on a client it answers true for a request the server
		// never sees, and the item stays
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
	//! Marks an item for DeleteDoomed. A universal storage reshuffles its slots on removal, so a walk that
	//! deletes as it goes skips items.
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
			// one that went with its container reads non-null until the end of the frame
			IEntity victim = m_aDoomed[i];
			if (victim && !victim.IsDeleted())
				ForceDelete(victim, m_aDoomedSeats[i]);
		}
		m_aDoomed.Clear();
		m_aDoomedSeats.Clear();
	}
}
