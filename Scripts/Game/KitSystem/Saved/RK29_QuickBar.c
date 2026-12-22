//------------------------------------------------------------------------------------------------
//! A saved kit's quick bar, keys 6 to 0. Client only: m_aQuickSlots is never replicated, every machine builds
//! its own. Keys 1 to 5 are never saved, because vanilla refiles them from the weapon slots, key 5 on every
//! primed grenade. SCR_CharacterQuickBarSerializer does save key 5; do not follow it.
//------------------------------------------------------------------------------------------------
class RK29_QuickBar
{
	static const int FIRST_SLOT = 5;
	static const int SLOT_COUNT = 5;

	//! The key of the trailing field in a preset record: see RK29_KitPresetStorage.QuickBarOf.
	static const string EXTRA_KEY = "qs=";

	//! "{0123456789ABCDEF}". Only the GUID is stored, not the path, so no "|" or "," can reach the record.
	protected static const int GUID_LENGTH = 18;

	//------------------------------------------------------------------------------------------------
	//! 5 -> 6, 9 -> 0.
	static int KeyOf(int index)
	{
		return (index + 1) % 10;
	}

	//------------------------------------------------------------------------------------------------
	//! "" for anything not shaped like a resource name.
	static string GuidOf(ResourceName prefab)
	{
		string s = prefab;
		if (s.Length() < GUID_LENGTH || s.Get(0) != "{" || s.Get(GUID_LENGTH - 1) != "}")
			return "";

		return s.Substring(0, GUID_LENGTH);
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName PrefabOf(IEntity entity)
	{
		if (!entity)
			return ResourceName.Empty;

		EntityPrefabData data = entity.GetPrefabData();
		if (!data)
			return ResourceName.Empty;

		return data.GetPrefabName();
	}

	//------------------------------------------------------------------------------------------------
	//! One field per key, "" for an empty one: "{A},,{B},,".
	static string Encode(notnull array<ResourceName> bar)
	{
		string value;
		foreach (int i, ResourceName prefab : bar)
		{
			if (i > 0)
				value += ",";
			value += GuidOf(prefab);
		}

		return value;
	}

	//------------------------------------------------------------------------------------------------
	//! False for anything Encode did not write. Split must keep empty fields, or every key after one shifts.
	//! A short list is filled up with empty keys: nothing proves Split keeps the empty fields at the end.
	static bool Decode(string value, notnull array<string> outGuids)
	{
		outGuids.Clear();

		array<string> fields = {};
		value.Split(",", fields, false);
		if (fields.IsEmpty() || fields.Count() > SLOT_COUNT)
			return false;

		while (fields.Count() < SLOT_COUNT)
			fields.Insert("");

		foreach (string field : fields)
		{
			if (field != "" && GuidOf(field) != field)
			{
				outGuids.Clear();
				return false;
			}

			outGuids.Insert(field);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! This client's own living body; null while possessing another.
	static IEntity SaveableBody()
	{
		SCR_PlayerController pc = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!pc || pc.IsPossessing())
			return null;

		ChimeraCharacter character = ChimeraCharacter.Cast(pc.GetControlledEntity());
		if (!character)
			return null;

		CharacterControllerComponent ctrl = character.GetCharacterController();
		if (!ctrl || ctrl.IsDead())
			return null;

		return character;
	}

	//------------------------------------------------------------------------------------------------
	//! Empty for a key that holds no item. A squad command on a key is not gear and counts as empty.
	static bool Capture(notnull IEntity character, notnull array<ResourceName> outBar)
	{
		outBar.Clear();

		SCR_CharacterInventoryStorageComponent storage = SCR_CharacterInventoryStorageComponent.Cast(
			character.FindComponent(SCR_CharacterInventoryStorageComponent));
		if (!storage)
			return false;

		for (int i = FIRST_SLOT; i < FIRST_SLOT + SLOT_COUNT; i++)
		{
			outBar.Insert(PrefabOf(storage.GetItemFromQuickSlot(i)));
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! One prefab per missing copy: smoke on two keys needs two smokes. False when the kit cannot be
	//! resolved.
	static bool MissingFrom(string kitName, string picksWire, notnull array<ResourceName> bar,
		notnull array<ResourceName> outMissing)
	{
		outMissing.Clear();

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!mgr)
			return false;

		RK29_Kit kit = mgr.Kits().Find(kitName);
		if (!kit)
			return false;

		array<ref RK29_ChoicePick> picks = {};
		RK29_ChoicePicks.ParsePicks(picksWire, picks);

		RK29_ResolvedKit resolved = kit.Resolve(mgr.Setup(), picks);

		map<string, int> carried = new map<string, int>();
		CountKit(resolved.m_Kit, carried);

		foreach (ResourceName prefab : bar)
		{
			string guid = GuidOf(prefab);
			if (guid == "")
				continue;

			int left;
			if (carried.Find(guid, left) && left > 0)
				carried.Set(guid, left - 1);
			else
				outMissing.Insert(prefab);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! By GUID, exactly what Eligible can pick, or a bar would save that never restores. Left out: clothes,
	//! loaded magazines, guns, and the one grenade RK29_WeaponPass primes into its slot.
	protected static void CountKit(notnull RK29_KitStruct kit, notnull map<string, int> outCounts)
	{
		foreach (RK29_KitItemBatch batch : kit.m_aItems)
		{
			foreach (ResourceName prefab : batch.m_aPrefabs)
				AddCount(outCounts, prefab);
		}

		foreach (string slot, ResourceName prefab : kit.m_mEquipment)
			AddCount(outCounts, prefab);

		foreach (string key, ResourceName prefab : kit.m_mGarmentAttachments)
		{
			if (prefab != ResourceName.Empty)
				AddCount(outCounts, prefab);
		}

		string primed = GuidOf(RK29_WeaponPass.GrenadeToPrime(kit));
		int n;
		if (primed != "" && outCounts.Find(primed, n))
			outCounts.Set(primed, n - 1);
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddCount(notnull map<string, int> counts, ResourceName prefab)
	{
		string guid = GuidOf(prefab);
		if (guid == "")
			return;

		int n;
		counts.Find(guid, n);
		counts.Set(guid, n + 1);
	}
}

//------------------------------------------------------------------------------------------------
//! The one restore waiting on this client. Runs SETTLE_MS after every key has a new copy of its item: by then
//! the whole kit has arrived, and vanilla puts only arriving items on empty keys. After GIVE_UP_MS nothing is
//! touched and the player is told.
//------------------------------------------------------------------------------------------------
class RK29_QuickBarRestore
{
	protected static const float SETTLE_MS = 1000;
	protected static const float GIVE_UP_MS = 30000;

	protected static ref RK29_QuickBarRestore s_Instance;

	//! A restore never follows the player to another body.
	protected IEntity m_Body;

	//! One GUID per key 6 to 0, "" for a key the bar keeps empty.
	protected ref array<string> m_aWanted = {};

	//! Items on the body when the request left, null for a new body. They stay here until their deletion
	//! replicates, and counting them would restore onto the outgoing kit.
	protected ref map<EntityID, bool> m_mOld;

	protected string m_sKitName;
	protected string m_sPresetName;
	protected bool m_bSettling;

	protected IEntity m_SnapshotBody;
	protected ref map<EntityID, bool> m_mSnapshot;

	//! The saved kit the player applied from the menu. It wins over another one with the same picks.
	protected string m_sIntentKit;
	protected string m_sIntentPreset;

	//! The last body that became ours while not possessing. Control returning to it after a possession is not
	//! a new body, whatever order the flag and the entity change replicate in.
	protected IEntity m_OwnBody;

	//------------------------------------------------------------------------------------------------
	protected static RK29_QuickBarRestore Instance()
	{
		if (!s_Instance)
			s_Instance = new RK29_QuickBarRestore();

		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//! For seeds too, which re-dress a living body like a request. The watch and binocular slots are left
	//! out: DressEquipment keeps an item that is already right, so it would never get a new copy.
	static void NoteRequest(IEntity body)
	{
		RK29_QuickBarRestore self = Instance();
		self.m_SnapshotBody = null;
		self.m_mSnapshot = null;

		SCR_InventoryStorageManagerComponent manager = ManagerOf(body);
		if (!manager)
			return;

		array<IEntity> items = {};
		manager.GetItems(items);

		self.m_mSnapshot = new map<EntityID, bool>();
		foreach (IEntity item : items)
		{
			if (item && !InManagedEquipment(item, body))
				self.m_mSnapshot.Set(item.GetID(), true);
		}

		self.m_SnapshotBody = body;
	}

	//------------------------------------------------------------------------------------------------
	static void ForgetRequest()
	{
		if (!s_Instance)
			return;

		s_Instance.m_SnapshotBody = null;
		s_Instance.m_mSnapshot = null;
	}

	//------------------------------------------------------------------------------------------------
	//! For PresetFor, when two saved kits hold the same picks. "" forgets.
	static void NoteIntent(string kitName, string presetName)
	{
		RK29_QuickBarRestore self = Instance();
		self.m_sIntentKit = kitName;
		self.m_sIntentPreset = presetName;
	}

	//------------------------------------------------------------------------------------------------
	//! A live re-dress commits as it runs, so a living body is armed now. Without one the next possession
	//! arms.
	static void OnKitSaved(notnull SCR_PlayerController pc)
	{
		if (pc.IsPossessing())
			return;

		Instance().Arm(pc.GetControlledEntity());
	}

	//------------------------------------------------------------------------------------------------
	//! Arms only a new body: the previous one is gone or dead, and this is not our own after a possession. A
	//! stock row's body (Recruit, Training Staff) is armed as well; the owner ruled that not worth a check.
	static void OnPossessed(notnull SCR_PlayerController pc, IEntity from, IEntity to)
	{
		if (s_Instance && s_Instance.m_Body && s_Instance.m_Body != to)
			s_Instance.Disarm();

		if (!to || pc.IsPossessing() || IsAlive(from))
			return;

		RK29_QuickBarRestore self = Instance();
		if (to == self.m_OwnBody)
			return;

		self.m_OwnBody = to;
		self.Arm(to);
	}

	//------------------------------------------------------------------------------------------------
	//! Statics survive a world rebuild in the same process.
	static void Clear()
	{
		if (!s_Instance)
			return;

		s_Instance.Disarm();
		s_Instance = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void Arm(IEntity body)
	{
		Disarm();

		// taken by whichever arm comes next: a snapshot is only about the request just sent
		map<EntityID, bool> old;
		if (body && body == m_SnapshotBody)
			old = m_mSnapshot;
		m_SnapshotBody = null;
		m_mSnapshot = null;

		if (!IsAlive(body))
			return;

		SCR_InventoryStorageManagerComponent manager = ManagerOf(body);
		if (!manager)
			return;

		string kitName = RK29_LocalStash.Kit();
		string presetName = PresetFor(kitName, RK29_LocalStash.Picks());
		if (presetName == "")
			return;

		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!store)
			return;

		string value = store.QuickBarOf(kitName, presetName);
		if (value == "")
			return;

		if (!RK29_QuickBar.Decode(value, m_aWanted))
		{
			Print(string.Format("[RK29] quick bar: saved kit '%1' holds a quick bar this build cannot"
				+ " read - left alone", presetName), LogLevel.WARNING);
			return;
		}

		m_Body = body;
		m_mOld = old;
		m_sKitName = kitName;
		m_sPresetName = presetName;

		manager.m_OnItemAddedInvoker.Insert(OnItemAdded);
		GetGame().GetCallqueue().CallLater(GiveUp, GIVE_UP_MS, false);

		// a new body can already carry everything by the time it is ours
		Check();
	}

	//------------------------------------------------------------------------------------------------
	//! The manager is looked up every time, never kept: a component is not Managed, so a kept pointer dangles
	//! once a world teardown deletes the body. An IEntity is set to null on delete.
	protected void Disarm()
	{
		SCR_InventoryStorageManagerComponent manager = ManagerOf(m_Body);
		if (manager)
			manager.m_OnItemAddedInvoker.Remove(OnItemAdded);

		ScriptCallQueue queue = GetGame().GetCallqueue();
		if (queue)
		{
			queue.Remove(GiveUp);
			queue.Remove(Apply);
		}

		m_Body = null;
		m_mOld = null;
		m_aWanted.Clear();
		m_bSettling = false;
	}

	//------------------------------------------------------------------------------------------------
	protected string PresetFor(string kitName, string picksWire)
	{
		RK29_KitPresetStorage store = RK29_KitPresetStorage.GetInstance();
		if (!store)
			return "";

		string name = store.NameForPicks(kitName, picksWire);
		if (name == "" || m_sIntentKit != kitName || m_sIntentPreset == "" || m_sIntentPreset == name)
			return name;

		RK29_KitPreset answer = store.Find(kitName, name);
		RK29_KitPreset intent = store.Find(kitName, m_sIntentPreset);
		if (answer && intent && intent.m_sPicks == answer.m_sPicks)
			return m_sIntentPreset;

		return name;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnItemAdded(IEntity item, BaseInventoryStorageComponent storage)
	{
		Check();
	}

	//------------------------------------------------------------------------------------------------
	protected void Check()
	{
		if (m_bSettling || !m_Body)
			return;

		array<IEntity> chosen = {};
		int unmet;
		if (!Assign(chosen, unmet))
			return;

		m_bSettling = true;
		SCR_InventoryStorageManagerComponent manager = ManagerOf(m_Body);
		if (manager)
			manager.m_OnItemAddedInvoker.Remove(OnItemAdded);

		GetGame().GetCallqueue().Remove(GiveUp);
		GetGame().GetCallqueue().CallLater(Apply, SETTLE_MS, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Assigned again rather than reused from Check: an item can have been used or dropped since.
	protected void Apply()
	{
		m_bSettling = false;

		if (!m_Body || m_Body != SCR_PlayerController.GetLocalControlledEntity() || !IsAlive(m_Body)
			|| Possessing())
		{
			Disarm();
			return;
		}

		array<IEntity> chosen = {};
		int unmet;
		if (!Assign(chosen, unmet))
		{
			GiveUp();
			return;
		}

		SCR_CharacterInventoryStorageComponent storage = SCR_CharacterInventoryStorageComponent.Cast(
			m_Body.FindComponent(SCR_CharacterInventoryStorageComponent));
		if (!storage)
		{
			Disarm();
			return;
		}

		foreach (int i, IEntity item : chosen)
		{
			int index = RK29_QuickBar.FIRST_SLOT + i;
			if (item)
				storage.StoreItemToQuickSlot(item, index, true);
			else
				storage.RemoveItemFromQuickSlotAtIndex(index);
		}

		SCR_WeaponSwitchingBaseUI.RefreshQuickSlots();

		RK29_Log.Trace(string.Format("[RK29] quick bar: restored '%1' of %2", m_sPresetName,
			m_sKitName));
		Disarm();
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla's bar stays as it is. Nothing is said for a body that died waiting or an AI a Game Master
	//! possesses.
	protected void GiveUp()
	{
		if (!IsAlive(m_Body) || Possessing())
		{
			Disarm();
			return;
		}

		array<IEntity> chosen = {};
		int unmet = -1;
		Assign(chosen, unmet);

		string missing;
		if (unmet >= 0)
			missing = string.Format(" - key %1 never got a new %2",
				RK29_QuickBar.KeyOf(RK29_QuickBar.FIRST_SLOT + unmet), m_aWanted[unmet]);

		Print(string.Format("[RK29] quick bar: '%1' of %2 not restored%3", m_sPresetName, m_sKitName,
			missing), LogLevel.WARNING);
		SCR_NotificationsComponent.SendLocal(ENotification.RK29_QUICKBAR_NOT_RESTORED);
		Disarm();
	}

	//------------------------------------------------------------------------------------------------
	//! One item per filled key, or false with outUnmet the first position (0 to 4) that has none. An item
	//! already on its key keeps it.
	protected bool Assign(notnull array<IEntity> outChosen, out int outUnmet)
	{
		outChosen.Clear();
		outUnmet = -1;

		SCR_InventoryStorageManagerComponent manager = ManagerOf(m_Body);
		if (!manager)
			return false;

		SCR_CharacterInventoryStorageComponent storage = SCR_CharacterInventoryStorageComponent.Cast(
			m_Body.FindComponent(SCR_CharacterInventoryStorageComponent));
		if (!storage)
			return false;

		array<IEntity> items = {};
		manager.GetItems(items);

		array<string> guids = {};
		foreach (IEntity item : items)
		{
			guids.Insert(RK29_QuickBar.GuidOf(RK29_QuickBar.PrefabOf(item)));
		}

		set<IEntity> taken = new set<IEntity>();
		foreach (int i, string wanted : m_aWanted)
		{
			if (wanted == "")
			{
				outChosen.Insert(null);
				continue;
			}

			int index = RK29_QuickBar.FIRST_SLOT + i;
			IEntity pick;

			IEntity current = storage.GetItemFromQuickSlot(index);
			if (current && !taken.Contains(current))
			{
				int at = items.Find(current);
				if (at >= 0 && guids[at] == wanted && Eligible(current))
					pick = current;
			}

			// copies on keys 1 to 5 come last: taking one would empty a key this bar never writes
			for (int pass = 0; pass < 2 && !pick; pass++)
			{
				foreach (int j, IEntity candidate : items)
				{
					if (!candidate || guids[j] != wanted || taken.Contains(candidate)
						|| !Eligible(candidate))
						continue;

					int on = storage.GetEntityIndexInQuickslots(candidate);
					if (pass == 0 && on >= 0 && on < RK29_QuickBar.FIRST_SLOT)
						continue;

					pick = candidate;
					break;
				}
			}

			if (!pick)
			{
				outUnmet = i;
				return false;
			}

			taken.Insert(pick);
			outChosen.Insert(pick);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Never an item from before the request, one in a weapon slot (its own key would go empty) or one inside
	//! a weapon. The attachment-storage test catches a grenade launcher's chamber, whose holder has no
	//! BaseWeaponComponent. The body has one for its weapon slots, so it is exempt from the holder test.
	protected bool Eligible(notnull IEntity item)
	{
		if (m_mOld && m_mOld.Contains(item.GetID()))
			return false;

		InventoryItemComponent iic = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (!iic)
			return false;

		InventoryStorageSlot slot = iic.GetParentSlot();
		if (!slot)
			return false;

		BaseInventoryStorageComponent storage = slot.GetStorage();
		if (!storage)
			return false;

		if (EquipedWeaponStorageComponent.Cast(storage)
			|| WeaponAttachmentsStorageComponent.Cast(storage))
			return false;

		IEntity holder = storage.GetOwner();
		if (holder && holder != m_Body && holder.FindComponent(BaseWeaponComponent))
			return false;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Asked again when a timer fires: OnPossessed can see a possessed AI become ours before m_bIsPossessing
	//! has replicated.
	protected static bool Possessing()
	{
		SCR_PlayerController pc = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		return pc && pc.IsPossessing();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool InManagedEquipment(notnull IEntity item, IEntity body)
	{
		InventoryItemComponent iic = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (!iic)
			return false;

		InventoryStorageSlot slot = iic.GetParentSlot();
		if (!slot || !slot.GetStorage())
			return false;

		return RK29_BodyStorages.IsManagedEquipmentStorage(slot.GetStorage(), body);
	}

	//------------------------------------------------------------------------------------------------
	protected static SCR_InventoryStorageManagerComponent ManagerOf(IEntity body)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(body);
		if (!character)
			return null;

		CharacterControllerComponent ctrl = character.GetCharacterController();
		if (!ctrl)
			return null;

		return SCR_InventoryStorageManagerComponent.Cast(ctrl.GetInventoryStorageManager());
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsAlive(IEntity body)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(body);
		if (!character)
			return false;

		CharacterControllerComponent ctrl = character.GetCharacterController();
		return ctrl && !ctrl.IsDead();
	}
}
