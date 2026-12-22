//------------------------------------------------------------------------------------------------
//! Hangs the chosen attachments on the guns, and takes off what the kit ruled out.
//------------------------------------------------------------------------------------------------
class RK29_AttachmentPass
{
	protected static const int ATTACHMENT_WALK_DEPTH = 3;

	//------------------------------------------------------------------------------------------------
	//! Clears go before mounts, so a None in one group cannot take off what another just seated. Mounts need
	//! no order while the part a bayonet requires (its flash hider) is on the gun's own prefab. They would if
	//! a muzzle group could replace that hider, or for RHS's Optic_Infratech1tws, which has a rail of its
	//! own.
	static void ApplyAttachmentOrders(notnull RK29_DressPass pass,
		notnull array<ref RK29_AttachmentOrder> orders)
	{
		for (int round = 0; round < 2; round++)
		{
			foreach (RK29_AttachmentOrder order : orders)
			{
				if (!order)
					continue;
				bool clears = order.m_sPrefab == ResourceName.Empty;
				if (clears != (round == 0))
					continue;

				IEntity owner;
				if (!pass.m_mGuns.Find(order.m_iOwnerSlot, owner) || !owner)
				{
					pass.Note(string.Format(
						"[RK29] attachment order skipped - weapon slot %1 (%2) is empty",
						order.m_iOwnerSlot, order.m_sOwnerWeaponId), LogLevel.WARNING);
					continue;
				}

				ApplyAttachment(pass, owner, order.m_sPrefab, order.m_sProbe);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! An empty prefab empties the seat that `probe` names. If the attachment does not fit, what it displaced
	//! goes back.
	protected static bool ApplyAttachment(notnull RK29_DressPass pass, notnull IEntity weapon,
		ResourceName attachment, ResourceName probe)
	{
		// the gun's prefab may already carry this very part, and FindSeatFor prefers an empty seat to the one
		// holding it, so the gun would get two
		if (attachment != ResourceName.Empty && HasAttachment(weapon, attachment))
			return true;

		RK29_SeatDecision decision = DecideSeat(weapon, attachment, probe);
		if (decision.m_Occupant)
		{
			pass.ForceDelete(decision.m_Occupant, decision.m_Seat);
		}

		if (attachment == ResourceName.Empty)
			return true;

		if (!InsertAttachment(pass, weapon, attachment))
		{
			pass.Note(string.Format("[RK29] attachment did not fit weapon: %1", attachment),
				LogLevel.WARNING);
			if (decision.m_sOccupant != ResourceName.Empty)
				InsertAttachment(pass, weapon, decision.m_sOccupant);
			return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_SeatDecision DecideSeat(notnull IEntity weapon, ResourceName attachment, ResourceName probe)
	{
		return DecideSeatAt(SeatFor(weapon, attachment, probe));
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_SeatDecision DecideSeatAt(InventoryStorageSlot seat)
	{
		RK29_SeatDecision decision = new RK29_SeatDecision();
		if (!seat)
			return decision;

		decision.m_Seat = seat;
		decision.m_Occupant = seat.GetAttachedEntity();
		decision.m_sOccupant = RK29_PrefabName.Of(decision.m_Occupant);
		return decision;
	}

	//------------------------------------------------------------------------------------------------
	//! The seat an order speaks for: the occupied one its attachment would take; for a clear, the one holding
	//! the probe; else where the probe would go. With no probe it is the weapon's sight seat by type, which
	//! misses a sight seated outside AttachmentOptics (RHS's AttachmentMBS): such a gun needs a group.
	protected static InventoryStorageSlot SeatFor(notnull IEntity weapon, ResourceName attachment, ResourceName probe)
	{
		if (attachment != ResourceName.Empty)
		{
			InventoryStorageSlot seat = FindSeatFor(weapon, attachment);
			if (seat && seat.GetAttachedEntity())
				return seat;
		}

		if (probe != ResourceName.Empty)
		{
			if (attachment == ResourceName.Empty)
			{
				InventoryStorageSlot holding = SeatHolding(weapon, probe);
				if (holding)
					return holding;
			}
			return FindSeatFor(weapon, probe);
		}

		return OpticsSeatByType(weapon);
	}

	//------------------------------------------------------------------------------------------------
	protected static InventoryStorageSlot FindSeatFor(notnull IEntity weapon, ResourceName attachment)
	{
		BaseInventoryStorageComponent ignored;
		return FindSeatFor(weapon, attachment, ignored);
	}

	//------------------------------------------------------------------------------------------------
	//! The first slot on the weapon, or on anything mounted to it, that takes `attachment`; an empty one
	//! before an occupied one. `outStorage` owns that slot, which for a mounted rail is the rail's storage.
	//! Null when the attachment declares no mount type, cannot be read or fits nowhere: fall back on the
	//! engine's routing then, never drop the attachment.
	protected static InventoryStorageSlot FindSeatFor(notnull IEntity weapon, ResourceName attachment, out BaseInventoryStorageComponent outStorage)
	{
		outStorage = null;
		if (attachment == ResourceName.Empty)
			return null;

		array<string> attachTypes = RK29_GunFacts.AttachTypesOf(attachment);
		if (!attachTypes || attachTypes.IsEmpty())
			return null;

		array<BaseInventoryStorageComponent> storages = {};
		CollectAttachmentStorages(weapon, storages);

		InventoryStorageSlot taken;
		BaseInventoryStorageComponent takenStorage;

		foreach (BaseInventoryStorageComponent storage : storages)
		{
			for (int i = 0, n = storage.GetSlotsCount(); i < n; i++)
			{
				InventoryStorageSlot slot = storage.GetSlot(i);
				if (!slot || !SlotAccepts(slot, attachTypes))
					continue;

				if (!slot.GetAttachedEntity())
				{
					outStorage = storage;
					return slot;
				}

				if (!taken)
				{
					taken = slot;
					takenStorage = storage;
				}
			}
		}

		outStorage = takenStorage;
		return taken;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool SlotAccepts(notnull InventoryStorageSlot slot, notnull array<string> attachTypes)
	{
		AttachmentSlotComponent asc = AttachmentSlotComponent.Cast(slot.GetParentContainer());
		if (!asc)
			return false;
		BaseAttachmentType slotType = asc.GetAttachmentSlotType();
		if (!slotType)
			return false;

		string slotTypeName = slotType.Type().ToString();
		foreach (string attachType : attachTypes)
		{
			if (RK29_GunFacts.MountFits(attachType, slotTypeName))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Slot id -1 lets the engine choose. That is the fallback for an attachment whose prefab declares no
	//! mount type, which the offer cannot check either.
	protected static bool InsertAttachment(notnull RK29_DressPass pass, notnull IEntity weapon, ResourceName prefab)
	{
		BaseInventoryStorageComponent seatStorage;
		InventoryStorageSlot seat = FindSeatFor(weapon, prefab, seatStorage);
		if (seat && seatStorage && pass.SpawnInto(prefab, seatStorage, seat.GetID()))
			return true;

		array<BaseInventoryStorageComponent> storages = {};
		CollectAttachmentStorages(weapon, storages);
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			if (pass.SpawnInto(prefab, storage, -1))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The weapon's own storage first, then those of what is mounted to it. Looks for the engine class, not
	//! the SCR_ one, because a modded weapon may use the base component.
	protected static void CollectAttachmentStorages(IEntity entity, notnull array<BaseInventoryStorageComponent> outStorages)
	{
		WalkAttachmentStorages(entity, outStorages, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected static void WalkAttachmentStorages(IEntity entity, notnull array<BaseInventoryStorageComponent> outStorages, int depth)
	{
		if (!entity || depth > ATTACHMENT_WALK_DEPTH)
			return;

		WeaponAttachmentsStorageComponent attachStorage = WeaponAttachmentsStorageComponent.Cast(
			entity.FindComponent(WeaponAttachmentsStorageComponent));
		if (!attachStorage)
			return;

		outStorages.Insert(attachStorage);
		for (int i = 0, n = attachStorage.GetSlotsCount(); i < n; i++)
		{
			InventoryStorageSlot slot = attachStorage.GetSlot(i);
			if (slot)
				WalkAttachmentStorages(slot.GetAttachedEntity(), outStorages, depth + 1);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HasAttachment(IEntity entity, ResourceName prefab)
	{
		return SeatHolding(entity, prefab) != null;
	}

	//------------------------------------------------------------------------------------------------
	protected static InventoryStorageSlot SeatHolding(IEntity entity, ResourceName prefab)
	{
		if (!entity || prefab == ResourceName.Empty)
			return null;

		array<BaseInventoryStorageComponent> storages = {};
		CollectAttachmentStorages(entity, storages);
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			for (int i = 0, n = storage.GetSlotsCount(); i < n; i++)
			{
				InventoryStorageSlot slot = storage.GetSlot(i);
				if (!slot || !slot.GetAttachedEntity())
					continue;
				if (RK29_Prefabs.SamePrefab(RK29_PrefabName.Of(slot.GetAttachedEntity()), prefab))
					return slot;
			}
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The first slot of an AttachmentOptics type, nested ones included, since a scope can sit on a mount.
	protected static InventoryStorageSlot OpticsSeatByType(IEntity weapon)
	{
		return WalkOpticsSeat(weapon, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected static InventoryStorageSlot WalkOpticsSeat(IEntity entity, int depth)
	{
		if (!entity || depth > ATTACHMENT_WALK_DEPTH)
			return null;

		WeaponAttachmentsStorageComponent attachStorage = WeaponAttachmentsStorageComponent.Cast(
			entity.FindComponent(WeaponAttachmentsStorageComponent));
		if (!attachStorage)
			return null;

		for (int i = 0, n = attachStorage.GetSlotsCount(); i < n; i++)
		{
			InventoryStorageSlot slot = attachStorage.GetSlot(i);
			if (!slot)
				continue;

			if (IsOpticsSlot(slot))
				return slot;

			InventoryStorageSlot deeper = WalkOpticsSeat(slot.GetAttachedEntity(), depth + 1);
			if (deeper)
				return deeper;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsOpticsSlot(InventoryStorageSlot slot)
	{
		if (!slot)
			return false;

		AttachmentSlotComponent asc = AttachmentSlotComponent.Cast(slot.GetParentContainer());
		if (!asc || !asc.GetAttachmentSlotType())
			return false;

		return asc.GetAttachmentSlotType().Type().IsInherited(AttachmentOptics);
	}
}
