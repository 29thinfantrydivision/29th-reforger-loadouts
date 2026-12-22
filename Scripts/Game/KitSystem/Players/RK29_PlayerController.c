//------------------------------------------------------------------------------------------------
//! Carries kit requests to the server, and restores the owner's stance and drawn weapon after a kit lands.
//------------------------------------------------------------------------------------------------
modded class SCR_PlayerController
{
	//! How long to keep trying once the draw is possible. Later than this and the player has drawn it.
	protected static const float RK29_RESTORE_TIMEOUT_MS = 1000;

	//! Longest a spawn draw waits to become possible, so an aborted spawn does not poll forever.
	protected static const float RK29_SPAWN_DRAW_CAP_MS = 30000;

	//! TryEquipRightHandItem can refuse, so each draw is checked against the hand and tried again.
	protected static const float RK29_EQUIP_RETRY_MS = 250;

	protected static const int RK29_POLL_MS = 50;

	protected static const int RK29_TAG_LINE_MAX_CHARS = 128;

	//! A longer name is dropped unread, so a hostile one never reaches a log line.
	protected static const int RK29_KIT_NAME_MAX_CHARS = 128;

	protected static const float RK29_ADS_OUT_CAP_MS = 1500;

	//! Past this the request is cancelled, never forced: deleting a gun mid-reload is what the wait prevents.
	//! The server waits as long (HANDS_SETTLE_TIMEOUT_MS).
	protected static const float RK29_HANDS_FREE_CAP_MS = 3000;

	//! Hands busy for less than this send no notification.
	protected static const float RK29_WAIT_NOTIFY_MS = 250;

	protected string m_RK29_SendKitName;
	protected string m_RK29_SendChoices;
	protected bool   m_RK29_SendIsSeed;
	protected float  m_RK29_SendAfter;
	protected float  m_RK29_SendAdsDeadline;
	protected float  m_RK29_SendDeadline;
	protected float  m_RK29_SendQueuedAt;
	protected bool   m_RK29_SendNotified;

	//! The server dresses whatever body is controlled on arrival, so a request for another body is dropped.
	protected IEntity m_RK29_SendBody;

	protected int   m_RK29_DrawStance;
	protected float m_RK29_DrawDynStance;
	protected RplId m_RK29_DrawWeaponId;
	protected RplId m_RK29_DrawCharacterId;
	protected bool  m_RK29_DrawStanceDone;
	protected float m_RK29_DrawDeadline;
	protected float m_RK29_DrawNextTry;

	//! A spawn draw has no stance to restore and no deleted weapon to clear from the hand.
	protected bool  m_RK29_DrawIsSpawn;

	//! False for a spawn draw until the body is ours and the weapon has replicated.
	protected bool  m_RK29_DrawAnchored;

	protected float m_RK29_DrawHardDeadline;

	protected int   m_RK29_DrawAttempts;
	protected float m_RK29_DrawArmedAt;

	//------------------------------------------------------------------------------------------------
	//! Waits until the hands are free: this client sees its own reload or item change at once, the server
	//! only later.
	void RK29_RequestKit(string kitName, string choices)
	{
		RK29_QueueSend(kitName, choices, false);
	}

	//------------------------------------------------------------------------------------------------
	//! One request waits at a time, and a newer request or seed replaces it.
	protected void RK29_QueueSend(string kitName, string choices, bool isSeed)
	{
		GetGame().GetCallqueue().Remove(RK29_PollSendKit);

		float now = GetGame().GetWorld().GetWorldTime();
		m_RK29_SendQueuedAt = now;
		m_RK29_SendNotified = false;
		m_RK29_SendKitName = kitName;
		m_RK29_SendChoices = choices;
		m_RK29_SendIsSeed  = isSeed;
		m_RK29_SendAfter   = 0;
		m_RK29_SendAdsDeadline = 0;
		m_RK29_SendDeadline = now + RK29_HANDS_FREE_CAP_MS;
		m_RK29_SendBody = GetControlledEntity();

		// before anything on the body changes: the saved quick bar waits for new copies only
		RK29_QuickBarRestore.NoteRequest(m_RK29_SendBody);

		CharacterControllerComponent ctrl = RK29_ControlledCtrl();
		if (ctrl && ctrl.IsWeaponADS())
		{
			// the camera stays on the weapon until IsWeaponADS() is off and GetADSTime() has passed, so the
			// server must not delete the weapon sooner
			ctrl.SetWeaponADSInput(false);
			ctrl.SetWeaponADS(false);
			m_RK29_SendAdsDeadline = now + RK29_ADS_OUT_CAP_MS;
		}

		// before the wait, not at the send: the wait must never be waiting on the gadget
		if (ctrl)
			RK29_PutAwayGadget(ctrl);

		if (RK29_SendWaiting(now))
		{
			GetGame().GetCallqueue().CallLater(RK29_PollSendKit, RK29_POLL_MS, true);
			return;
		}

		RK29_SendKit();
	}

	//------------------------------------------------------------------------------------------------
	protected void RK29_PollSendKit()
	{
		if (GetControlledEntity() != m_RK29_SendBody)
		{
			GetGame().GetCallqueue().Remove(RK29_PollSendKit);
			RK29_Log.Trace("[RK29] kit request dropped - the body it was for has changed");
			return;
		}

		float now = GetGame().GetWorld().GetWorldTime();
		bool waiting = RK29_SendWaiting(now);
		if (waiting && now < m_RK29_SendDeadline)
		{
			if (!m_RK29_SendNotified && now >= m_RK29_SendQueuedAt + RK29_WAIT_NOTIFY_MS)
				RK29_ShowApplyWaiting();
			return;
		}

		GetGame().GetCallqueue().Remove(RK29_PollSendKit);
		if (!waiting)
		{
			RK29_SendKit();
			return;
		}

		RK29_Log.Trace("[RK29] kit request cancelled - hands never came free on this client");
		RK29_QuickBarRestore.ForgetRequest();
		RK29_ShowApplyCancelled();
	}

	//------------------------------------------------------------------------------------------------
	protected bool RK29_SendWaiting(float now)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return false;
		CharacterControllerComponent ctrl = character.GetCharacterController();
		if (!ctrl)
			return false;

		if (now < m_RK29_SendAdsDeadline)
		{
			if (ctrl.IsWeaponADS())
				return true;

			if (m_RK29_SendAfter <= 0)
			{
				m_RK29_SendAfter = now + ctrl.GetADSTime() * 1000;
				return true;
			}

			if (now < m_RK29_SendAfter)
				return true;
		}

		return RK29_Hands.IsBusy(character);
	}

	//------------------------------------------------------------------------------------------------
	//! A gadget in the hand is attached, not stored, so the server's strip cannot see it and the player would
	//! end up with two. Not SCR_GadgetManagerComponent.RemoveHeldGadget(): it cannot skip the animation,
	//! which would then play after the kit is on.
	protected void RK29_PutAwayGadget(notnull CharacterControllerComponent ctrl)
	{
		if (!ctrl.IsGadgetInHands())
			return;

		ctrl.SetGadgetRaisedModeWanted(false);
		ctrl.RemoveGadgetFromHand(true);
	}

	//------------------------------------------------------------------------------------------------
	protected void RK29_SendKit()
	{
		CharacterControllerComponent ctrl = RK29_ControlledCtrl();
		if (ctrl)
		{
			if (ctrl.IsWeaponADS())
			{
				ctrl.SetWeaponADSInput(false);
				ctrl.SetWeaponADS(false);
			}

			RK29_PutAwayGadget(ctrl);
		}

		if (m_RK29_SendIsSeed)
			Rpc(RK29_RpcAsk_SeedKit, m_RK29_SendKitName, m_RK29_SendChoices);
		else
			Rpc(RK29_RpcAsk_Kit, m_RK29_SendKitName, m_RK29_SendChoices);
	}

	//------------------------------------------------------------------------------------------------
	protected CharacterControllerComponent RK29_ControlledCtrl()
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return null;
		return character.GetCharacterController();
	}

	//------------------------------------------------------------------------------------------------
	override void OnControlledEntityChanged(IEntity from, IEntity to)
	{
		super.OnControlledEntityChanged(from, to);

		if (GetGame().GetPlayerController() != this)
			return;

		if (to)
			RK29_LoadoutMenu.RegisterListeners();

		RK29_QuickBarRestore.OnPossessed(this, from, to);
	}

	//------------------------------------------------------------------------------------------------
	//! Only for busy hands: the aim blend-out alone is over before anyone could read it.
	protected void RK29_ShowApplyWaiting()
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return;
		RK29_EHandsBusy reason = RK29_Hands.BusyReason(character);
		if (reason == RK29_EHandsBusy.NONE)
			return;

		m_RK29_SendNotified = true;
		SCR_NotificationsComponent.SendLocal(ENotification.RK29_KIT_WAITING_HANDS, reason);
	}

	//------------------------------------------------------------------------------------------------
	protected void RK29_ShowApplyCancelled()
	{
		SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.ACTION_FAILED);
		SCR_NotificationsComponent.SendLocal(ENotification.RK29_KIT_NOT_APPLIED);
	}

	//------------------------------------------------------------------------------------------------
	void RK29_NotifyApplyCancelled_S()
	{
		Rpc(RK29_RpcDo_ApplyCancelled);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RK29_RpcDo_ApplyCancelled()
	{
		// no RK29_QuickBarRestore.ForgetRequest here: this cancel names no request and can arrive after the
		// next one took its snapshot. A stale snapshot is harmless, the next request replaces it
		RK29_ShowApplyCancelled();
	}

	//------------------------------------------------------------------------------------------------
	void RK29_NotifyItemsDropped_S(int count, string itemList)
	{
		Rpc(RK29_RpcDo_ItemsDropped, count, itemList);
	}

	//------------------------------------------------------------------------------------------------
	void RK29_NotifyKitSaved_S(string kitName, string picksWire)
	{
		Rpc(RK29_RpcDo_KitSaved, kitName, picksWire);
	}

	//------------------------------------------------------------------------------------------------
	//! characterId is needed: for a few frames after a respawn the client still controls the previous body.
	void RK29_NotifyRestoreState_S(int stance, float dynStance, RplId weaponId, RplId characterId)
	{
		Rpc(RK29_RpcDo_RestoreState, stance, dynStance, weaponId, characterId);
	}

	//------------------------------------------------------------------------------------------------
	//! Asks the owner to draw the new body's primary: see RK29_PlayerDresser.RequestSpawnDraw_S.
	void RK29_NotifySpawnDraw_S(RplId weaponId, RplId characterId)
	{
		Rpc(RK29_RpcDo_SpawnDraw, weaponId, characterId);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RK29_RpcDo_RestoreState(int stance, float dynStance, RplId weaponId, RplId characterId)
	{
		m_RK29_DrawStance      = stance;
		m_RK29_DrawDynStance   = dynStance;
		m_RK29_DrawWeaponId    = weaponId;
		m_RK29_DrawCharacterId = characterId;
		m_RK29_DrawStanceDone  = false;
		m_RK29_DrawNextTry     = 0;
		m_RK29_DrawAttempts    = 0;
		m_RK29_DrawIsSpawn     = false;
		m_RK29_DrawAnchored    = true;

		m_RK29_DrawArmedAt      = GetGame().GetWorld().GetWorldTime();
		m_RK29_DrawDeadline     = m_RK29_DrawArmedAt + RK29_RESTORE_TIMEOUT_MS;
		m_RK29_DrawHardDeadline = m_RK29_DrawDeadline;

		// kept on the controller, not in callqueue arguments, so a second request replaces the first
		GetGame().GetCallqueue().Remove(RK29_PollRestore);
		GetGame().GetCallqueue().CallLater(RK29_PollRestore, RK29_POLL_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RK29_RpcDo_SpawnDraw(RplId weaponId, RplId characterId)
	{
		m_RK29_DrawWeaponId    = weaponId;
		m_RK29_DrawCharacterId = characterId;
		m_RK29_DrawStanceDone  = true; // a fresh body spawns erect - nothing to restore
		m_RK29_DrawNextTry     = 0;
		m_RK29_DrawAttempts    = 0;
		m_RK29_DrawIsSpawn     = true;
		m_RK29_DrawAnchored    = false;

		m_RK29_DrawArmedAt      = GetGame().GetWorld().GetWorldTime();
		m_RK29_DrawHardDeadline = m_RK29_DrawArmedAt + RK29_SPAWN_DRAW_CAP_MS;
		m_RK29_DrawDeadline     = m_RK29_DrawHardDeadline;

		GetGame().GetCallqueue().Remove(RK29_PollRestore);
		GetGame().GetCallqueue().CallLater(RK29_PollRestore, RK29_POLL_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void RK29_PollRestore()
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(GetControlledEntity());
		CharacterControllerComponent ctrl;
		if (character && RK29_IsRequestedBody(character))
			ctrl = character.GetCharacterController();

		if (ctrl)
		{
			// a spawn draw's time starts here: on a first spawn the RPC can come many seconds before the
			// world has streamed in
			if (!m_RK29_DrawAnchored)
			{
				bool weaponHere = Replication.FindItem(m_RK29_DrawWeaponId) != null;
				if (weaponHere || !m_RK29_DrawWeaponId.IsValid())
				{
					m_RK29_DrawAnchored = true;
					m_RK29_DrawDeadline = Math.Min(
						GetGame().GetWorld().GetWorldTime() + RK29_RESTORE_TIMEOUT_MS,
						m_RK29_DrawHardDeadline);
				}
			}

			// a seat keeps its own pose and refuses stance changes
			if (!m_RK29_DrawStanceDone && !character.IsInVehicle())
			{
				m_RK29_DrawStanceDone = true;
				RK29_RestoreStance(ctrl);
			}

			if (RK29_TryDraw(character, ctrl))
			{
				RK29_StopDraw();
				return;
			}
		}

		if (GetGame().GetWorld().GetWorldTime() < m_RK29_DrawDeadline)
			return;

		RK29_StopDraw();
		RK29_GiveUpDraw(ctrl);
	}

	//------------------------------------------------------------------------------------------------
	//! ctrl is null when the body never became ours. The hand is cleared because the animation graph still
	//! points at the deleted weapon, but not when the player has drawn something.
	protected void RK29_GiveUpDraw(CharacterControllerComponent ctrl)
	{
		if (!m_RK29_DrawIsSpawn && ctrl && !RK29_HeldWeapon(ctrl))
			ctrl.TryEquipRightHandItem(null, EEquipItemType.EEquipTypeUnarmedDeliberate, true);

		string context = "re-kit";
		if (m_RK29_DrawIsSpawn)
			context = "spawn";

		if (!ctrl)
			Print(string.Format(
				"[RK29] gave up on the %1 draw - the body was never ours on this client",
				context), LogLevel.WARNING);
		else if (m_RK29_DrawAttempts == 0)
			Print(string.Format("[RK29] gave up on the %1 draw - the weapon never replicated in",
				context), LogLevel.WARNING);
		else
			Print(string.Format(
				"[RK29] gave up on the %1 draw - %2 attempts and it never reached the hand",
				context, m_RK29_DrawAttempts), LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	protected void RK29_StopDraw()
	{
		GetGame().GetCallqueue().Remove(RK29_PollRestore);
	}

	//------------------------------------------------------------------------------------------------
	//! Entities have no OnDelete hook, and a poll left armed would fire on a deleted controller.
	void ~SCR_PlayerController()
	{
		ScriptCallQueue queue = GetGame().GetCallqueue();
		if (queue)
		{
			queue.Remove(RK29_PollRestore);
			queue.Remove(RK29_PollSendKit);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! GetCurrentWeapon() returns the slot component for a slotted weapon, so it is unwrapped before
	//! comparing.
	protected static IEntity RK29_HeldWeapon(CharacterControllerComponent ctrl)
	{
		BaseWeaponManagerComponent wm = ctrl.GetWeaponManagerComponent();
		if (!wm)
			return null;

		BaseWeaponComponent current = wm.GetCurrentWeapon();
		if (!current)
			return null;

		WeaponSlotComponent slot = WeaponSlotComponent.Cast(current);
		if (slot)
			return slot.GetWeaponEntity();

		return current.GetOwner();
	}

	//------------------------------------------------------------------------------------------------
	//! An invalid id means the server could not name the body, so any body will do.
	protected bool RK29_IsRequestedBody(IEntity character)
	{
		if (!m_RK29_DrawCharacterId.IsValid())
			return true;

		RplComponent rpl = RplComponent.Cast(character.FindComponent(RplComponent));
		return rpl && rpl.Id() == m_RK29_DrawCharacterId;
	}

	//------------------------------------------------------------------------------------------------
	protected void RK29_RestoreStance(CharacterControllerComponent ctrl)
	{
		if (ctrl.GetStance() != m_RK29_DrawStance)
		{
			int change = ECharacterStanceChange.STANCECHANGE_TOERECTED;
			if (m_RK29_DrawStance == ECharacterStance.CROUCH)
				change = ECharacterStanceChange.STANCECHANGE_TOCROUCH;
			else if (m_RK29_DrawStance == ECharacterStance.PRONE)
				change = ECharacterStanceChange.STANCECHANGE_TOPRONE;
			if (ctrl.CanChangeStance(change))
				ctrl.SetStanceChange(change);
		}

		if (ctrl.CanSetDynamicStance(m_RK29_DrawDynStance))
			ctrl.SetDynamicStance(m_RK29_DrawDynStance);
	}

	//------------------------------------------------------------------------------------------------
	//! True when the request is over: drawn, impossible, or overtaken by the player. Unconfirmed fix: aimed
	//! at "weapon stuck in a bad animation state after apply", never seen to work on a repro.
	protected bool RK29_TryDraw(SCR_ChimeraCharacter character, CharacterControllerComponent ctrl)
	{
		// a vehicle can be left again, but ending the draw there is deliberate
		if (ctrl.IsDead() || ctrl.IsUnconscious() || character.IsInVehicle())
			return true;

		if (!m_RK29_DrawWeaponId.IsValid())
		{
			// the strip may have deleted a held throwable, which leaves the animation graph on a stale item
			if (!RK29_HeldWeapon(ctrl))
				ctrl.TryEquipRightHandItem(null, EEquipItemType.EEquipTypeUnarmedDeliberate, true);
			return true;
		}

		// by id: the old weapon may still exist here, and the same prefab given back looks the same
		IEntity weapon;
		RplComponent rpl = RplComponent.Cast(Replication.FindItem(m_RK29_DrawWeaponId));
		if (rpl)
			weapon = rpl.GetEntity();
		if (!weapon)
			return false; // still streaming in - keep waiting

		// through the weapon manager: GetRightHandItem() is null while the active item is a weapon
		if (RK29_HeldWeapon(ctrl) == weapon)
			return true;

		float now = GetGame().GetWorld().GetWorldTime();
		if (now < m_RK29_DrawNextTry)
			return false;

		// a second item change on top of one in progress jams the animation graph
		if (ctrl.IsChangingItem())
			return false;

		m_RK29_DrawNextTry = now + RK29_EQUIP_RETRY_MS;
		m_RK29_DrawAttempts = m_RK29_DrawAttempts + 1;

		// The old weapon was deleted while the animation graph still pointed at it. SelectWeapon() plays the
		// switch animation out of that state and gets stuck; this call with swap on skips it, as vanilla's
		// ApplyCharacterDataLoadoutString does.
		ctrl.TryEquipRightHandItem(weapon, EEquipItemType.EEquipTypeWeapon, true);

		// always lowered: the weapon the player had raised no longer exists
		ctrl.SetWeaponRaised(false);

		// the call only says the draw was accepted; the next poll reads the hand
		return false;
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RK29_RpcDo_KitSaved(string kitName, string picksWire)
	{
		RK29_LocalStash.Mark(kitName, picksWire);

		// what the server settled on, not what the menu asked for
		RK29_KitLastUsedStore store = RK29_KitLastUsedStore.GetInstance();
		if (store)
			store.Mark(kitName, picksWire);

		// after the stash, which it reads
		RK29_QuickBarRestore.OnKitSaved(this);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RK29_RpcDo_ItemsDropped(int count, string itemList)
	{
		string body = count.ToString() + " item(s) did not fit in your inventory and were left out";
		if (itemList != string.Empty)
			body += ":\n" + itemList;
		else
			body += ".";
		SCR_HintManagerComponent.ShowCustomHint(body, "KIT APPLIED", 10);
	}

	//------------------------------------------------------------------------------------------------
	//! Loses to anything the server already holds, unlike a request. A Game Master moving a living player to
	//! another side gets that body re-dressed, so it waits like a request.
	void RK29_SeedKit(string kitName, string choices)
	{
		RK29_QueueSend(kitName, choices, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Sent as typed: only the server parses it.
	void RK29_AskKitTag(string line)
	{
		Rpc(RK29_RpcAsk_KitTag, line);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RK29_RpcAsk_KitTag(string line)
	{
		if (line.Length() > RK29_TAG_LINE_MAX_CHARS)
			return;

		string answer = RK29_KitTags.Ask_S(GetPlayerId(), line);
		Rpc(RK29_RpcDo_KitTagAnswer, answer);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RK29_RpcDo_KitTagAnswer(string answer)
	{
		RK29_KitTags.ShowChatLine(answer);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RK29_RpcAsk_SeedKit(string kitName, string choices)
	{
		if (kitName.Length() > RK29_KIT_NAME_MAX_CHARS
			|| choices.Length() > RK29_ChoicePicks.WIRE_MAX_CHARS)
		{
			Print(string.Format("[RK29] kit seed dropped - oversized (player %1: name %2 chars,"
				+ " picks %3 chars)", GetPlayerId(), kitName.Length(), choices.Length()),
				LogLevel.WARNING);
			return;
		}

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!mgr)
		{
			Print("[RK29] kit seed dropped - manager never booted", LogLevel.ERROR);
			return;
		}
		mgr.Players().Seed_S(GetPlayerId(), kitName, choices);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RK29_RpcAsk_Kit(string kitName, string choices)
	{
		if (kitName.Length() > RK29_KIT_NAME_MAX_CHARS
			|| choices.Length() > RK29_ChoicePicks.WIRE_MAX_CHARS)
		{
			Print(string.Format("[RK29] kit request dropped - oversized (player %1: name %2 chars,"
				+ " picks %3 chars)", GetPlayerId(), kitName.Length(), choices.Length()),
				LogLevel.WARNING);
			return;
		}

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!mgr)
		{
			Print("[RK29] kit request dropped - manager never booted", LogLevel.ERROR);
			return;
		}
		mgr.Players().Request_S(GetPlayerId(), kitName, choices);
	}
}
