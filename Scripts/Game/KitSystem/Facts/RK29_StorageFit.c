//------------------------------------------------------------------------------------------------
//! Whether a storage or a seat would take an item, and how big and heavy that item is.
//------------------------------------------------------------------------------------------------
class RK29_StorageFit
{
	//! "<garment>#<slot id>|<prefab>" -> whether that mount takes it, leaving aside what is in it now.
	static ref map<string, bool> s_mMountFit = new map<string, bool>();

	static ref map<ResourceName, float> s_mDimCache = new map<ResourceName, float>();
	static ref map<ResourceName, float> s_mVolumeCache = new map<ResourceName, float>();

	static ref map<ResourceName, float> s_mLiveWeight = new map<ResourceName, float>();

	//------------------------------------------------------------------------------------------------
	//! Asked of the storage on both routes, never of the manager: that cannot answer on a client
	//! (RK29_DressPass.m_bLocal), and two judges would make the preview pack differently from the apply.
	static bool CanTake(ResourceName prefab, BaseInventoryStorageComponent storage, int slotId)
	{
		if (!storage)
			return false;

		// a mount inherits the base CanStoreResource, which says yes to anything, so the whole kit would pile
		// onto one seat. Cargo storages override it with the real volume and weight checks
		if (slotId >= 0)
			return MountAccepts(storage, slotId, prefab);

		if (!storage.CanStoreResource(prefab, slotId))
			return false;

		return TakesLiveWeight(storage, prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! CanStoreResource weighs the empty item: a belt box is 0.25 kg there and 3.15 kg alive. A nearly full
	//! pouch says yes, the real insert refuses, and on the server the order is accepted but the item never
	//! lands. So vanilla's two weight tests are asked again with the live weight.
	protected static bool TakesLiveWeight(notnull BaseInventoryStorageComponent storage,
		ResourceName prefab)
	{
		SCR_UniversalInventoryStorageComponent universal = SCR_UniversalInventoryStorageComponent.Cast(storage);
		IEntity owner = storage.GetOwner();
		if (!universal || !owner)
			return true;

		float weight = LiveWeight(prefab, owner);
		if (weight < 0)
			return true;

		if (!universal.IsAdditionalWeightOk(weight))
			return false;

		// vanilla's CheckParentWeightLimit: a pouch also answers to the vest it hangs on
		IEntity parent = owner.GetParent();
		if (!parent || ChimeraCharacter.Cast(parent))
			return true;

		SCR_UniversalInventoryStorageComponent parentStorage = SCR_UniversalInventoryStorageComponent.Cast(
			parent.FindComponent(SCR_UniversalInventoryStorageComponent));
		if (!parentStorage)
			return true;

		return parentStorage.IsAdditionalWeightOk(weight);
	}

	//------------------------------------------------------------------------------------------------
	//! Spawns one copy, weighs it and deletes it, once a session. -1 for no answer; a copy that would not
	//! spawn is tried again next time.
	protected static float LiveWeight(ResourceName prefab, notnull IEntity near)
	{
		float weight;
		if (s_mLiveWeight.Find(prefab, weight))
			return weight;

		Resource res = Resource.Load(prefab);
		if (!res || !res.IsValid())
			return -1;

		IEntity probe = GetGame().SpawnEntityPrefabLocal(res, near.GetWorld());
		if (!probe)
			return -1;

		weight = -1;
		InventoryItemComponent item = InventoryItemComponent.Cast(probe.FindComponent(InventoryItemComponent));
		if (item)
			weight = item.GetTotalWeight();
		SCR_EntityHelper.DeleteEntityAndChildren(probe);

		s_mLiveWeight.Set(prefab, weight);
		return weight;
	}

	//------------------------------------------------------------------------------------------------
	//! Asked of a spawned copy, and cached per garment prefab. A loop answers through CanAttachItem (its
	//! AllowedItemTypes) and the storage's CanStoreItem, where RHS keeps its own rule per loop. Never ask
	//! FindSuitableSlotForItem about a loop: it names only the first free one. Kept on purpose (owner
	//! ruling): RHS refuses its plain loops once all its own are full, so the server may refuse here what the
	//! cache allows, as it does for a player.
	protected static bool MountAccepts(notnull BaseInventoryStorageComponent storage, int slotId,
		ResourceName prefab)
	{
		InventoryStorageSlot seat = EmptySeat(storage, slotId);
		if (!seat)
			return false;

		string key = RK29_PrefabName.OwnerFileOf(storage) + "#" + slotId.ToString() + "|" + prefab;

		bool known;
		if (s_mMountFit.Find(key, known))
			return known;

		bool accepts = false;

		Resource res = Resource.Load(prefab);
		IEntity owner = storage.GetOwner();
		if (res && res.IsValid() && owner)
		{
			IEntity probe = GetGame().SpawnEntityPrefabLocal(res, owner.GetWorld());
			if (probe)
			{
				accepts = SeatTakes(storage, seat, slotId, probe);
				SCR_EntityHelper.DeleteEntityAndChildren(probe);

				// a probe that would not spawn is not an answer, so it is not remembered
				s_mMountFit.Set(key, accepts);
			}
		}

		return accepts;
	}

	//------------------------------------------------------------------------------------------------
	static bool CanTakeItem(notnull IEntity item, BaseInventoryStorageComponent storage,
		int slotId)
	{
		if (!storage)
			return false;

		if (slotId >= 0)
		{
			InventoryStorageSlot seat = EmptySeat(storage, slotId);
			if (!seat)
				return false;

			return SeatTakes(storage, seat, slotId, item);
		}

		return storage.CanStoreItem(item, slotId);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool SeatTakes(notnull BaseInventoryStorageComponent storage,
		notnull InventoryStorageSlot seat, int slotId, notnull IEntity item)
	{
		EquipmentStorageSlot loop = EquipmentStorageSlot.Cast(seat);
		if (loop)
			return loop.CanAttachItem(item) && storage.CanStoreItem(item, slotId);

		InventoryStorageSlot offered = storage.FindSuitableSlotForItem(item);
		return offered && offered.GetID() == slotId;
	}

	//------------------------------------------------------------------------------------------------
	//! For -1, the seat the storage itself offers. An occupied seat is refused, because AttachEntity deletes
	//! whatever is in it.
	static InventoryStorageSlot LocalSlotFor(notnull BaseInventoryStorageComponent storage,
		notnull IEntity item, int slotId)
	{
		if (slotId < 0)
		{
			InventoryStorageSlot offered = storage.FindSuitableSlotForItem(item);
			if (offered && offered.GetAttachedEntity())
				return null;
			return offered;
		}

		return EmptySeat(storage, slotId);
	}

	//------------------------------------------------------------------------------------------------
	//! Callers name a seat by slot id, or by index for loadout and cloth-node slots, where the two are equal
	//! on every body in use. So the id is matched first and the index is the fallback.
	protected static InventoryStorageSlot EmptySeat(notnull BaseInventoryStorageComponent storage,
		int slotId)
	{
		int count = storage.GetSlotsCount();
		for (int i = 0; i < count; i++)
		{
			InventoryStorageSlot slot = storage.GetSlot(i);
			if (slot && slot.GetID() == slotId)
			{
				if (slot.GetAttachedEntity())
					return null;
				return slot;
			}
		}

		if (slotId < count)
		{
			InventoryStorageSlot byIndex = storage.GetSlot(slotId);
			if (byIndex && !byIndex.GetAttachedEntity())
				return byIndex;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! In cm, -1 for none. Containers limit this (MaxItemSize) rather than volume.
	static float ItemMaxDimension(ResourceName prefab)
	{
		float dim;
		if (s_mDimCache.Find(prefab, dim))
			return dim;
		if (ReadItemSize(prefab) && s_mDimCache.Find(prefab, dim))
			return dim;
		return -1;
	}

	//------------------------------------------------------------------------------------------------
	static float ItemVolume(ResourceName prefab)
	{
		float volume;
		if (s_mVolumeCache.Find(prefab, volume))
			return volume;
		if (ReadItemSize(prefab) && s_mVolumeCache.Find(prefab, volume))
			return volume;
		return -1;
	}

	//------------------------------------------------------------------------------------------------
	//! No size authored is cached as -1, not 0, which would rank it with the smallest real item. A prefab
	//! that would not load is not cached: the next try may succeed.
	protected static bool ReadItemSize(ResourceName prefab)
	{
		Resource res = Resource.Load(prefab);
		if (!res || !res.IsValid())
			return false;

		IEntitySource src = res.GetResource().ToEntitySource();
		if (!src)
			return false;

		float dim = -1;
		float volume = -1;
		for (int i = 0, n = src.GetComponentCount(); i < n; i++)
		{
			IEntityComponentSource comp = src.GetComponent(i);
			if (!comp || !comp.GetClassName().Contains("InventoryItemComponent"))
				continue;

			BaseContainer attr = comp.GetObject("Attributes");
			if (attr)
			{
				BaseContainer phys = attr.GetObject("ItemPhysAttributes");
				if (phys)
				{
					vector dims;
					if (phys.Get("ItemDimensions", dims))
					{
						dim = Math.Max(dims[0], Math.Max(dims[1], dims[2]));
						volume = dims[0] * dims[1] * dims[2];
					}

					float authored;
					if (phys.Get("ItemVolume", authored))
						volume = Math.Max(volume, authored);
				}
			}
			break;
		}

		s_mDimCache.Set(prefab, dim);
		s_mVolumeCache.Set(prefab, volume);
		return true;
	}
}
