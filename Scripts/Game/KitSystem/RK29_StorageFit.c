//------------------------------------------------------------------------------------------------
//! Whether a storage or a seat would take an item, and how big and heavy that item is.
//------------------------------------------------------------------------------------------------
class RK29_StorageFit
{
	//! Does a named mount accept this prefab, keyed "<garment>#<slot id>|<prefab>" - see
	//! MountAccepts. Only the type answer is kept; occupancy is re-read live.
	static ref map<string, bool> s_mMountFit = new map<string, bool>();

	//! Largest authored side per prefab, read once - see ItemMaxDimension. Session-scoped: cleared
	//! at world start with the other prefab caches, or a Workbench edit to an item's dimensions
	//! would place by last session's size.
	static ref map<ResourceName, float> s_mDimCache = new map<ResourceName, float>();
	static ref map<ResourceName, float> s_mVolumeCache = new map<ResourceName, float>();

	//! Mass of one live copy per prefab, -1 where no copy would spawn - see LiveWeight.
	static ref map<ResourceName, float> s_mLiveWeight = new map<ResourceName, float>();

	//------------------------------------------------------------------------------------------------
	//! Would `storage` take `prefab` at `slotId`, asked of the storage itself on either route and
	//! never through the manager: the manager cannot answer on a client (see RK29_DressPass.m_bLocal), and two
	//! referees make the preview pack differently from the apply - a kit that fills its containers
	//! then fits on one machine and not the other. Placement stays the manager's where it has
	//! authority (SpawnInto), and a plan it refuses at the last moment reads as a drop like any
	//! other.
	//!
	//! The base CanStoreResource/CanStoreItem are script events implemented as `return true`
	//! (generated BaseInventoryStorageComponent), but the storages cargo actually goes in override
	//! them: SCR_UniversalInventoryStorageComponent runs PerformVolumeValidationForResource,
	//! IsAdditionalWeightOk and CheckParentWeightLimit, all locally and on any machine. It is NOT
	//! honest for a mount, which inherits the base event unchanged - hence MountAccepts below.
	static bool CanTake(ResourceName prefab, BaseInventoryStorageComponent storage, int slotId)
	{
		if (!storage)
			return false;

		// a mount does not override CanStoreResource, so the base event would say yes to anything -
		// and the planner scores a mount tier 0, so without this the whole kit piles onto one
		// seat. Cargo storages below need no such help: SCR_UniversalInventoryStorageComponent
		// overrides it with the real volume and weight checks.
		if (slotId >= 0)
			return MountAccepts(storage, slotId, prefab);

		if (!storage.CanStoreResource(prefab, slotId))
			return false;

		return TakesLiveWeight(storage, prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! CanStoreResource weighs a prefab by GetWeightFromResource, which reads the EMPTY item: a belt
	//! box is 0.25 kg there and 3.15 kg alive, a hand flare 0.7 and 0.95. A pouch near its
	//! m_fMaxWeight therefore says yes to what the real insert refuses - a drop on the client route,
	//! and on the authority an accepted order whose item never lands, so every later copy was sent
	//! to the same pouch and lost there. These are vanilla's two weight tests again
	//! (SCR_UniversalInventoryStorageComponent.CanStoreResource), asked with the live mass.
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
	//! What one copy of `prefab` weighs alive - the only honest answer, since every static ask is the
	//! empty item. Spawned once, weighed, deleted, cached for the session; -1 when no copy would spawn,
	//! which is not remembered. The probe spawns on whichever machine is placing - see MountAccepts.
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
	//! Would the mount at `slotId` take `prefab`, asked of a probe copy. A loop answers for itself
	//! (EquipmentStorageSlot.CanAttachItem, which honours the authored AllowedItemTypes), and so does
	//! the storage's CanStoreItem for that loop - the event the server insert asks, where RHS keeps
	//! its per-loop m_aCompatibleItemTypes rule, which CanAttachItem never sees. Never ask
	//! FindSuitableSlotForItem there, which names only the first free loop of several that take the
	//! item, so a cached answer from an empty pouch shut out every other loop. Any other seat is still
	//! compared with the one the engine names. Occupancy of the seat is re-read every call; the
	//! answer is cached as a property of the garment prefab. One exception is kept on purpose (owner
	//! ruling): RHS answers a plain loop on its pouch with "is any RHS loop still free", so that
	//! cached answer is the empty pouch's - refilling a plain loop after every RHS loop is full is
	//! refused by the server here exactly as it is for a player loading the pouch by hand.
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

				// a probe that would not spawn is not an answer - do not remember it
				s_mMountFit.Set(key, accepts);
			}
		}

		return accepts;
	}

	//------------------------------------------------------------------------------------------------
	//! CanTake for an item that already exists - the same ask on both routes, for the same reason.
	static bool CanTakeItem(notnull IEntity item, BaseInventoryStorageComponent storage,
		int slotId)
	{
		if (!storage)
			return false;

		// the item exists here, so the engine is asked without a probe - see MountAccepts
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
	//! The empty seat `slotId` names on `storage`, or for -1 the seat the storage itself offers the
	//! item. A seat already holding something is refused rather than overwritten: AttachEntity
	//! deletes a previous occupant, and the manager route would have refused the same insert.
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
	//! Callers name a seat two ways - by slot ID (weapon, attachment, magazine and equipment seats)
	//! and by index (loadout and cloth-node slots, where the two coincide on every body we field) -
	//! so the ID is matched first and the index is the fallback.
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
	//! Largest authored side, in cm. Containers gate on this (MaxItemSize), not on volume, so it
	//! decides how scarce an item's eligible space is.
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
	//! The entity source is the fully merged view - one read, no ancestry walk. -1 is "no size
	//! authored", cached as such: an item without one is not an item of size zero, and caching it as
	//! one puts it level with the smallest real item in the size tie-break. A prefab that would not
	//! load is not cached at all - a cold cache can refuse the first load and answer the second, and
	//! remembering the refusal would make it permanent (see RK29_ZoomRange.ReadZoomRange).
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
