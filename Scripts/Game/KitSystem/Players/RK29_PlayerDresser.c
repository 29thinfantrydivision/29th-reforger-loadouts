//------------------------------------------------------------------------------------------------
//! Puts a player's kit on their body: as it spawns, or live once its hands are free. Server only.
//------------------------------------------------------------------------------------------------

//! A live re-kit, resolved and waiting for the body's hands to come free.
class RK29_PendingApply
{
	int m_iPlayerId;
	int m_iGen;             // RK29_PlayerKitState.m_iApplyGen this was queued under
	ref RK29_PlayerSelection m_Selection; // committed only when the re-dress runs
	ref RK29_ResolvedKit m_Resolved;
	int m_iStance;
	float m_fDynStance;
	int m_iHeldSlot;        // weapon slot that was drawn, resolved to an RplId after the apply
	bool m_bHeldThrowable;  // that slot was a grenade/throwable slot: index alone cannot say (3 is shared)
	float m_fDeadline;
}

//------------------------------------------------------------------------------------------------
class RK29_PlayerDresser
{
	//! Past this the apply is cancelled, never forced: a long reload outlasts it. The client has already
	//! waited as long before asking, so this trips only on what the server learns late.
	protected static const float HANDS_SETTLE_TIMEOUT_MS = 3000;

	//! Kits use slots 0 to 2. On Character_Base the grenade and hand-weapon slots are 3, the throwable slot
	//! 4.
	protected static const int FIRST_THROWABLE_SLOT = 3;

	protected RK29_KitManager m_Manager;

	//------------------------------------------------------------------------------------------------
	void RK29_PlayerDresser(notnull RK29_KitManager manager)
	{
		m_Manager = manager;
	}

	//------------------------------------------------------------------------------------------------
	void Stop()
	{
		GetGame().GetCallqueue().Remove(ApplyWhenHandsFree_S);
	}

	//------------------------------------------------------------------------------------------------
	void Queue_S(int playerId, notnull SCR_ChimeraCharacter character,
		notnull RK29_PlayerSelection sel, notnull RK29_ResolvedKit resolved)
	{
		CharacterControllerComponent ctrl = character.GetCharacterController();
		RK29_PlayerKitState state = m_Manager.Players().StateOf(playerId);
		state.m_iApplyGen++;

		RK29_PendingApply pending = new RK29_PendingApply();
		pending.m_iPlayerId = playerId;
		pending.m_iGen = state.m_iApplyGen;
		pending.m_Selection = sel;
		pending.m_Resolved = resolved;
		pending.m_iStance = ctrl.GetStance();
		pending.m_fDynStance = ctrl.GetDynamicStance();
		pending.m_fDeadline = GetGame().GetWorld().GetWorldTime() + HANDS_SETTLE_TIMEOUT_MS;
		RememberDrawn(pending, ctrl);

		// once the round is live a re-kit is no free heal. Healing does not touch the hands, so it need not
		// wait; a player it stands up must not be put back down by the stance they lay in
		if (m_Manager.Phase().IsPreround())
		{
			bool wasDown = ctrl.GetLifeState() == ECharacterLifeState.INCAPACITATED;
			RK29_KitHeal.Heal_S(character);
			if (wasDown)
			{
				pending.m_iStance = ECharacterStance.STAND;
				pending.m_fDynStance = 1.0;
			}
		}

		state.m_Pending = pending;
		ApplyWhenHandsFree_S(pending);
	}

	//------------------------------------------------------------------------------------------------
	protected static void RememberDrawn(notnull RK29_PendingApply pending,
		notnull CharacterControllerComponent ctrl)
	{
		pending.m_iHeldSlot = -1;
		BaseWeaponManagerComponent wm = ctrl.GetWeaponManagerComponent();
		if (!wm || !wm.GetCurrentWeapon())
			return;

		WeaponSlotComponent drawn = wm.GetCurrentSlot();
		if (!drawn)
			return;

		pending.m_iHeldSlot = drawn.GetWeaponSlotIndex();
		pending.m_bHeldThrowable = IsThrowableSlot(drawn);
	}

	//------------------------------------------------------------------------------------------------
	void DressOnSpawn_S(int playerId, IEntity body, string factionKey)
	{
		RK29_PlayerSelection sel;
		if (Replication.IsServer() && body)
			sel = m_Manager.Players().SelectionForSpawn_S(playerId, factionKey);
		if (!sel)
		{
			Print(string.Format(
				"[RK29] Current Kit spawned with no usable stash - body stays bare (player %1,"
				+ " faction '%2')", playerId, factionKey), LogLevel.WARNING);
			return;
		}

		RK29_ResolvedKit resolved = sel.m_Kit.Resolve(m_Manager.Setup(), sel.m_aPicks);
		array<ResourceName> droppedItems;
		if (!RK29_KitApply.Apply_S(body, resolved, droppedItems, playerId))
		{
			Print(string.Format("[RK29] spawn apply failed hard for player %1 - body left as"
				+ " spawned", playerId), LogLevel.ERROR);
			return;
		}

		NotifyDropped_S(playerId, droppedItems);
		LogApplied_S(playerId, sel.m_Kit.m_sName, "spawn");
		RequestSpawnDraw_S(playerId, body, resolved.m_Kit);

		RK29_PlayerKitState state = m_Manager.Players().StateOf(playerId);
		state.m_iApplyGen++;
		state.m_bDressedAtSpawn = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Every spawn cancels an apply still waiting on the last body. A body from a kit's own row keeps its
	//! gear and takes only that kit's traits and face paint. A Current Kit body that was not dressed is left
	//! alone: this would strip its traits.
	void OnSpawned_S(int playerId, IEntity body)
	{
		RK29_PlayerKitState state = m_Manager.Players().StateOf(playerId);
		state.m_iApplyGen++;
		bool dressed = state.m_bDressedAtSpawn;
		state.m_bDressedAtSpawn = false;
		if (dressed || !body)
			return;

		SCR_BasePlayerLoadout row = RK29_PlayerKits.LoadoutOf(playerId);
		if (!row || RK29_CurrentKitLoadout.Cast(row))
			return;

		RK29_Kit kit = m_Manager.Kits().Find(row.GetLoadoutName());
		if (!kit)
			return;

		RK29_KitApply.ApplyTraits_S(body, kit.m_Standard);
		RK29_FacePaint.Apply(body, kit.m_Standard.m_eFacePaint, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Asks the owner to draw the primary. An equip on the server never held on a dedicated server: the
	//! owning client rebuilds its hands when it takes the body. Vanilla needs no draw because its prefabs
	//! carry a weapon in slot 0; our body has that slot empty.
	protected void RequestSpawnDraw_S(int playerId, notnull IEntity body, notnull RK29_KitStruct kit)
	{
		SCR_ChimeraCharacter spawnChar = SCR_ChimeraCharacter.Cast(body);
		if (!spawnChar)
			return;

		CharacterControllerComponent ctrl = spawnChar.GetCharacterController();
		if (!ctrl)
			return;

		IEntity primary = PrimaryWeaponOf(ctrl, kit);
		if (!primary)
			return;

		SCR_PlayerController pc = RK29_KitManager.PlayerControllerOf(playerId);
		if (pc)
			pc.RK29_NotifySpawnDraw_S(RplIdOf(primary), RplIdOf(body));
	}

	//------------------------------------------------------------------------------------------------
	//! The gun in slot 0, else the first one found. The grenade and throwable slots are listed too, before
	//! the guns, so they are skipped by index. With a kit, only the slots its guns took count: a full pack
	//! can park an item in an empty one.
	protected static IEntity PrimaryWeaponOf(notnull CharacterControllerComponent ctrl, RK29_KitStruct kit)
	{
		BaseWeaponManagerComponent wm = ctrl.GetWeaponManagerComponent();
		if (!wm)
			return null;

		array<WeaponSlotComponent> slots = {};
		wm.GetWeaponsSlots(slots);

		IEntity weapon;
		foreach (WeaponSlotComponent slot : slots)
		{
			if (!slot || !slot.GetWeaponEntity())
				continue;
			if (slot.GetWeaponSlotIndex() >= FIRST_THROWABLE_SLOT)
				continue;
			if (kit && !kit.m_mWeapons.Contains(slot.GetWeaponSlotIndex()))
				continue;
			if (slot.GetWeaponSlotIndex() == 0)
				return slot.GetWeaponEntity();
			if (!weapon)
				weapon = slot.GetWeaponEntity();
		}

		return weapon;
	}

	//------------------------------------------------------------------------------------------------
	//! An item change cannot be interrupted, so the strip waits for free hands. The client waited too, so
	//! this normally passes at once. Re-armed one frame at a time: Remove() goes by function, so cancelling a
	//! repeating call would cancel every player's. Unconfirmed fix, aimed at the launcher-swap bug, which is
	//! still open.
	protected void ApplyWhenHandsFree_S(RK29_PendingApply pending)
	{
		if (!pending)
			return;

		// a newer apply has its own m_Pending: clear only ours
		RK29_PlayerKitState state = m_Manager.Players().StateOf(pending.m_iPlayerId);
		if (state.m_iApplyGen != pending.m_iGen)
		{
			if (state.m_Pending == pending)
				state.m_Pending = null;
			return;
		}

		SCR_ChimeraCharacter character = RK29_KitManager.LivingCharacterOf(pending.m_iPlayerId);
		if (!character)
		{
			state.m_Pending = null;
			return;
		}

		// the strip cannot see a gadget in the hand, which would stay beside the kit's own
		CharacterControllerComponent ctrl = character.GetCharacterController();
		bool busy = RK29_Hands.IsBusy(character) || ctrl.IsGadgetInHands()
			|| ctrl.IsWeaponADS();
		if (busy && GetGame().GetWorld().GetWorldTime() < pending.m_fDeadline)
		{
			GetGame().GetCallqueue().CallLater(ApplyWhenHandsFree_S, 0, false, pending);
			return;
		}

		state.m_Pending = null;
		if (busy)
		{
			Print(string.Format("[RK29] kit apply cancelled - hands never came free on the server"
				+ " (player %1)", pending.m_iPlayerId), LogLevel.WARNING);
			SCR_PlayerController pc = RK29_KitManager.PlayerControllerOf(pending.m_iPlayerId);
			if (pc)
				pc.RK29_NotifyApplyCancelled_S();
			return;
		}

		ApplyPending_S(pending, character);
	}

	//------------------------------------------------------------------------------------------------
	//! The radio is tuned after the apply: the gadget manager knows it only once it is inserted.
	protected void ApplyPending_S(notnull RK29_PendingApply pending,
		notnull SCR_ChimeraCharacter character)
	{
		// a body Place refuses (no storage manager) was neither stripped nor dressed, but Apply_S had already
		// emptied its hands, so the restore below still runs
		array<ResourceName> droppedItems;
		bool applied = RK29_KitApply.Apply_S(character, pending.m_Resolved, droppedItems,
			pending.m_iPlayerId);
		if (applied)
		{
			NotifyDropped_S(pending.m_iPlayerId, droppedItems);

			if (m_Manager.Phase().IsPreround())
				LogApplied_S(pending.m_iPlayerId, pending.m_Selection.m_Kit.m_sName, "re-kit");
			else
			{
				LogApplied_S(pending.m_iPlayerId, pending.m_Selection.m_Kit.m_sName, "re-kit, round live");
				SCR_NotificationsComponent.SendToEveryone(ENotification.RK29_LIVE_REKIT, pending.m_iPlayerId);
			}

			// vanilla tunes no radio acquired after the spawn
			SCR_GroupsManagerComponent groups = SCR_GroupsManagerComponent.GetInstance();
			if (groups)
				groups.RK29_TuneToGroupFrequency_S(pending.m_iPlayerId, character);
		}

		RK29_KitStruct dressed;
		if (applied)
			dressed = pending.m_Resolved.m_Kit;

		SCR_PlayerController pc = RK29_KitManager.PlayerControllerOf(pending.m_iPlayerId);
		if (pc)
			pc.RK29_NotifyRestoreState_S(pending.m_iStance, pending.m_fDynStance,
				DrawTargetAfterApply(character, pending.m_iHeldSlot, pending.m_bHeldThrowable,
					dressed),
				RplIdOf(character));

		// even when Place refused the body: the request itself was good, and the next spawn dresses from it
		m_Manager.Players().Commit_S(pending.m_iPlayerId, pending.m_Selection);
	}

	//------------------------------------------------------------------------------------------------
	//! The weapon now in the slot that was drawn, else the primary if that was a gun slot. An invalid id
	//! makes the owner go unarmed: for a hand that held no weapon (-1), or a throwable the new kit does not
	//! carry. heldThrowable is needed because the grenade and hand-weapon slots share index 3.
	protected static RplId DrawTargetAfterApply(notnull SCR_ChimeraCharacter character, int heldSlot,
		bool heldThrowable, RK29_KitStruct kit)
	{
		if (heldSlot < 0)
			return RplId.Invalid();

		if (heldThrowable || !kit || kit.m_mWeapons.Contains(heldSlot))
		{
			RplId inSlot = WeaponRplIdInSlot(character, heldSlot, heldThrowable);
			if (inSlot.IsValid())
				return inSlot;
		}
		if (heldThrowable)
			return RplId.Invalid();

		return RplIdOf(PrimaryWeaponOf(character.GetCharacterController(), kit));
	}

	//------------------------------------------------------------------------------------------------
	protected static RplId RplIdOf(IEntity entity)
	{
		if (!entity)
			return RplId.Invalid();

		RplComponent rpl = RplComponent.Cast(entity.FindComponent(RplComponent));
		if (!rpl)
			return RplId.Invalid();

		return rpl.Id();
	}

	//------------------------------------------------------------------------------------------------
	//! By id: on the owner the old weapon may still be there, and the same prefab given back looks the same.
	protected static RplId WeaponRplIdInSlot(notnull SCR_ChimeraCharacter character, int slotIndex,
		bool throwable)
	{
		BaseWeaponManagerComponent wm = character.GetCharacterController().GetWeaponManagerComponent();
		if (!wm)
			return RplId.Invalid();

		array<WeaponSlotComponent> slots = {};
		wm.GetWeaponsSlots(slots);
		foreach (WeaponSlotComponent slot : slots)
		{
			if (!slot || slot.GetWeaponSlotIndex() != slotIndex || IsThrowableSlot(slot) != throwable)
				continue;
			return RplIdOf(slot.GetWeaponEntity());
		}
		return RplId.Invalid();
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla's two grenade slot classes each derive from WeaponSlotComponent directly, hence both casts.
	protected static bool IsThrowableSlot(notnull WeaponSlotComponent slot)
	{
		return CharacterGrenadeSlotComponent.Cast(slot) != null
			|| GrenadeSlotComponent.Cast(slot) != null;
	}

	//------------------------------------------------------------------------------------------------
	protected static void LogApplied_S(int playerId, string kitName, string context)
	{
		Print(string.Format("[RK29] kit '%1' applied to %2 (player %3, %4)", kitName,
			GetGame().GetPlayerManager().GetPlayerName(playerId), playerId, context),
			LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	protected static void NotifyDropped_S(int playerId, array<ResourceName> droppedItems)
	{
		if (!droppedItems || droppedItems.IsEmpty())
			return;
		SCR_PlayerController pc = RK29_KitManager.PlayerControllerOf(playerId);
		if (!pc)
			return;

		map<string, int> counts = new map<string, int>();
		array<string> order = {};
		foreach (ResourceName prefab : droppedItems)
		{
			string name = RK29_ItemNames.Get(prefab);
			int seen;
			if (!counts.Find(name, seen))
				order.Insert(name);
			counts.Set(name, seen + 1);
		}

		string itemList;
		foreach (string name : order)
		{
			if (itemList != string.Empty)
				itemList += "\n";
			int n = counts.Get(name);
			if (n > 1)
				itemList += n.ToString() + "x " + name;
			else
				itemList += name;
		}
		pc.RK29_NotifyItemsDropped_S(droppedItems.Count(), itemList);
	}
}
