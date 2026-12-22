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
	//! Ceiling on the hands-free wait, not the sequencer - the wait ends on the condition. Past it
	//! the apply is cancelled, never forced: a long reload outlasts it. The client has already
	//! waited the same length before asking, so this only trips on what the server learns late.
	protected static const float HANDS_SETTLE_TIMEOUT_MS = 3000;

	//! First slot index a kit never claims on Character_Base: ClaimSlot hands out 0-2 only; the
	//! grenade slot and the hand-weapon slot both sit at 3, the throwable slot at 4. Vanilla's
	//! restore draws only slotIdx < 3.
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
	//! Queue the re-dress of a living body, remembering what its owner has to be put back to.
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

		// Preround a re-kit hands out a clean body too; once the round is live it is not a free heal.
		// At once, because healing does not touch the hands. An incapacitated player it just stood up
		// must not be put back down by the stance they lay in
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

		// hands are usually already free, so the wait normally applies on this same tick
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
	//! Dress a body that just arrived from the Current Kit row, bare of any kit.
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
	//! Every spawn retires an apply still waiting on the last body. A body that came from a kit's own
	//! row keeps its gear as authored and only takes that kit's qualifications and face paint, which
	//! the config owns. One from the Current Kit row that was not dressed is not a bare side body, and
	//! stamping it would strip its qualifications.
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
	//! Ask the owner to draw the fresh body's primary at possession. Not done on the server: in-hands
	//! is controller state the owning client rebuilds when it takes the body, so a server equip in
	//! the spawn pass never held on a dedicated server. Vanilla needs neither because its prefabs
	//! carry a weapon in slot 0 with DefaultWeaponIndex 0, so every machine's engine arms the body
	//! at init; our body is the side's BaseLoadout with slot 0 empty.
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
	//! Slot 0 is the primary by kit-config convention. Same slot fallback vanilla's
	//! ApplyCharacterDataLoadoutString uses when the saved slot is gone. Gun slots only:
	//! GetWeaponsSlots lists the grenade and throwable slots too, and Character_Base declares them
	//! BEFORE the gun slots, so without the index test a kit with no gun would draw a grenade
	//! (vanilla's own restore filters the same way, SCR_PlayerArsenalLoadout: slotIdx < 3). With a
	//! kit, only the slots its guns claimed: a full pack can park an item in an empty one.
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
	//! Strip a body only once its hands are free, by vanilla's rule (RK29_Hands.IsBusy) - an
	//! item change cannot be interrupted. The owner drives its own commands and the server learns of
	//! them late, so the client waits on the same rule before asking and this is the backstop: it
	//! normally passes on the first tick. Re-scheduled one frame at a time: Remove() is keyed by
	//! function, so a repeating call cancelled for one player would cancel the rest.
	//! Unconfirmed fix: adopted on vanilla's rule, aimed at the still-open launcher-swap bug.
	protected void ApplyWhenHandsFree_S(RK29_PendingApply pending)
	{
		if (!pending)
			return;

		// a newer apply, a respawn or a disconnect has moved on, and only the newer apply owns the entry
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

		// a gadget still in the hands counts as busy: it is engine-attached where the strip
		// cannot see it, so applying over it leaves the old compass beside the one the kit brings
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
			// the body is untouched, bar the preround heal, which ran at request time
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
	//! The re-dress itself. Everything here is ordered after the apply: the announcement must
	//! never precede the gear, and the gadget manager only learns of the radio once it is
	//! inserted.
	protected void ApplyPending_S(notnull RK29_PendingApply pending,
		notnull SCR_ChimeraCharacter character)
	{
		// a body Place refuses (no storage manager) was neither stripped nor dressed, so there is
		// nothing to announce or re-tune - but Apply_S emptied the hands before asking, so the
		// restore below still runs: the old weapon is intact and goes back into the hand. Place
		// has already logged the refusal
		array<ResourceName> droppedItems;
		bool applied = RK29_KitApply.Apply_S(character, pending.m_Resolved, droppedItems,
			pending.m_iPlayerId);
		if (applied)
		{
			NotifyDropped_S(pending.m_iPlayerId, droppedItems);

			// mid-round the re-kit is announced rather than refused, and only for a body that got
			// dressed; the phase is read here because that is the moment the gear changed
			if (m_Manager.Phase().IsPreround())
				LogApplied_S(pending.m_iPlayerId, pending.m_Selection.m_Kit.m_sName, "re-kit");
			else
			{
				LogApplied_S(pending.m_iPlayerId, pending.m_Selection.m_Kit.m_sName, "re-kit, round live");
				SCR_NotificationsComponent.SendToEveryone(ENotification.RK29_LIVE_REKIT, pending.m_iPlayerId);
			}

			// the radio the dress just spawned sits on its authored channel and vanilla re-tunes
			// nothing acquired later. The spawn path needs none of this - see RK29_GroupsManager.c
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

		// even when Place refused the body: the request itself was good, and a spawn dresses from it
		m_Manager.Players().Commit_S(pending.m_iPlayerId, pending.m_Selection);
	}

	//------------------------------------------------------------------------------------------------
	//! What the owner draws after a live re-kit: the weapon now in the slot that was drawn, else -
	//! when the new kit seats nothing in a GUN slot that was drawn (launcher drawn, re-kit to a
	//! kit without one) - the primary, the same fallback the spawn path takes. An invalid id is
	//! what the owner answers with a deliberate unarmed state. It is reserved for a hand that held
	//! no weapon slot (-1: empty, a raised gadget) and for a held throwable the new kit does not
	//! carry: a grenade in hand reports its own slot, not -1, and putting a rifle into a hand that
	//! was holding a grenade is not a restore. Throwable-ness travels as a flag because the
	//! grenade slot and the hand-weapon slot share index 3 on Character_Base.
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
	//! Network id of the weapon now in `slotIndex`, so the client waits for that entity rather
	//! than for a slot to look occupied: the previous weapon may not be reaped client-side yet,
	//! and the same prefab handed back is indistinguishable by name. `throwable` picks which of
	//! the two slots sharing an index is meant (grenade vs hand-weapon, both 3).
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
	//! The two vanilla grenade slot classes derive from WeaponSlotComponent directly, so both casts.
	protected static bool IsThrowableSlot(notnull WeaponSlotComponent slot)
	{
		return CharacterGrenadeSlotComponent.Cast(slot) != null
			|| GrenadeSlotComponent.Cast(slot) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! The one line each successful apply to a player's body leaves in the server log.
	protected static void LogApplied_S(int playerId, string kitName, string context)
	{
		Print(string.Format("[RK29] kit '%1' applied to %2 (player %3, %4)", kitName,
			GetGame().GetPlayerManager().GetPlayerName(playerId), playerId, context),
			LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	//! One item per line, as for every list of gear the player is shown - the menu's
	//! overflow tip reads the same way. Same prefab dropped N times folds to "Nx Name" so the
	//! hint stays one line per item rather than one per copy.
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
