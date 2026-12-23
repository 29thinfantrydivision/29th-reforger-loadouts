//------------------------------------------------------------------------------------------------
//! Our own backup of the player's RK29 keybinds, as "action|device|bind|filter" records. A settings save in a
//! session without this mod can drop them from the engine's file; that is reasoned from how the engine
//! behaves, not reproduced.
//------------------------------------------------------------------------------------------------
class RK29_KeybindPrefs : JsonApiStruct
{
	ref array<string> m_aRecords = {};

	protected static const string PREFS_FILE = "$profile:RK29_Keybinds.json";
	protected static const string UNBOUND    = "<unbound>";

	protected static bool s_bRestoreDone;

	//------------------------------------------------------------------------------------------------
	void RK29_KeybindPrefs()
	{
		RegV("m_aRecords");
	}

	//------------------------------------------------------------------------------------------------
	static void RestoreOnce()
	{
		if (s_bRestoreDone)
			return;

		InputManager im = GetGame().GetInputManager();
		if (!im)
			return;

		InputBinding binding = im.CreateUserBinding();
		if (!binding)
			return;

		s_bRestoreDone = true;

		// an unreadable file looks the same as none, and SyncFromEngine then overwrites it, so say so
		RK29_KeybindPrefs prefs = new RK29_KeybindPrefs();
		if (RK29_ProfileFile.Read(prefs, PREFS_FILE))
			prefs.RestoreLost(binding);
		else
			Print("[RK29] keybind backup " + PREFS_FILE + " did not load - nothing to restore this"
				+ " session (first run, or the file is unreadable)", LogLevel.NORMAL);

		SyncFromEngine(binding);
	}

	//------------------------------------------------------------------------------------------------
	//! Writes the engine's bindings of our actions to the backup, unless nothing changed.
	static void SyncFromEngine(InputBinding binding = null)
	{
		if (!binding)
		{
			InputManager im = GetGame().GetInputManager();
			if (!im)
				return;

			binding = im.CreateUserBinding();
			if (!binding)
				return;
		}

		array<string> actions = {};
		array<EInputDeviceType> devices = {};
		GetActions(actions);
		GetDevices(devices);

		RK29_KeybindPrefs prefs = new RK29_KeybindPrefs();
		foreach (string action : actions)
		{
			foreach (EInputDeviceType device : devices)
			{
				string preset = PresetFor(action, device);
				if (binding.IsDefault(action, device, preset))
					continue;

				string deviceName = DeviceName(device);
				array<string> raw = {};
				binding.GetBindings(action, raw, device, preset, false);
				if (raw.IsEmpty())
				{
					prefs.m_aRecords.Insert(action + "|" + deviceName + "|" + UNBOUND + "|");
					continue;
				}

				foreach (int i, string bind : raw)
				{
					string filter = binding.GetFilter(action, device, preset, i);
					prefs.m_aRecords.Insert(action + "|" + deviceName + "|" + bind + "|" + filter);
				}
			}
		}

		RK29_KeybindPrefs stored = new RK29_KeybindPrefs();
		if (RK29_ProfileFile.Read(stored, PREFS_FILE) && SameRecords(stored.m_aRecords, prefs.m_aRecords))
			return;

		RK29_ProfileFile.Write(prefs, PREFS_FILE);
	}

	//------------------------------------------------------------------------------------------------
	//! Compares in order: both sides are built by the same walk.
	protected static bool SameRecords(array<string> left, array<string> right)
	{
		if (!left || !right || left.Count() != right.Count())
			return false;

		foreach (int i, string record : left)
		{
			if (record != right[i])
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Restores what the backup holds and the engine has at default. A binding that is not at default is
	//! newer than the backup and stays.
	protected void RestoreLost(InputBinding binding)
	{
		array<string> actions = {};
		array<EInputDeviceType> devices = {};
		GetActions(actions);
		GetDevices(devices);

		bool changed = false;
		foreach (string action : actions)
		{
			foreach (EInputDeviceType device : devices)
			{
				string preset = PresetFor(action, device);
				if (!binding.IsDefault(action, device, preset))
					continue;

				array<string> binds = {};
				array<string> filters = {};
				if (!Collect(action, DeviceName(device), binds, filters))
					continue;

				binding.CreateUserBinding(action, device, preset);
				for (int i = binding.GetBindingsCount(action, device, preset) - 1; i >= 0; i--)
					binding.RemoveBinding(action, device, preset, i);

				foreach (int bindIdx, string bind : binds)
				{
					if (bind != UNBOUND)
						binding.AddBinding(action, preset, bind, filters[bindIdx]);
				}

				changed = true;
			}
		}

		if (changed)
			binding.Save();
	}

	//------------------------------------------------------------------------------------------------
	//! False when the file has no record, meaning the default. An unbound action answers true, with UNBOUND.
	protected bool Collect(string action, string deviceName, out notnull array<string> binds, out notnull array<string> filters)
	{
		string prefix = action + "|" + deviceName + "|";
		foreach (string record : m_aRecords)
		{
			if (!record.StartsWith(prefix))
				continue;

			string payload = record.Substring(prefix.Length(), record.Length() - prefix.Length());
			int sep = payload.LastIndexOf("|");
			if (sep < 0)
				continue;

			binds.Insert(payload.Substring(0, sep));
			filters.Insert(payload.Substring(sep + 1, payload.Length() - sep - 1));
		}

		return !binds.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected static void GetActions(out notnull array<string> actions)
	{
		actions.Insert("RK29_ToggleKitMenu");
		actions.Insert("RK29_DialogApply");
		actions.Insert("RK29_StepFive");
		actions.Insert("RK29_StepTen");
	}

	//------------------------------------------------------------------------------------------------
	//! Must match the FilterPreset in chimeraInputCommon.conf and m_sPreset in keyBindingMenu.conf: the
	//! vanilla rows bind under that preset, and an empty one addresses nothing.
	protected static string PresetFor(string action, EInputDeviceType device)
	{
		string preset = "click";
		if (action == "RK29_StepFive" || action == "RK29_StepTen")
			preset = "hold";

		if (device == EInputDeviceType.GAMEPAD)
			return "gamepad:" + preset;

		return preset;
	}

	//------------------------------------------------------------------------------------------------
	protected static void GetDevices(out notnull array<EInputDeviceType> devices)
	{
		devices.Insert(EInputDeviceType.KEYBOARD);
		devices.Insert(EInputDeviceType.MOUSE);
		devices.Insert(EInputDeviceType.GAMEPAD);
	}

	//------------------------------------------------------------------------------------------------
	//! Names, not enum values, so the file survives a change of the engine's enum.
	protected static string DeviceName(EInputDeviceType device)
	{
		switch (device)
		{
			case EInputDeviceType.KEYBOARD: return "KEYBOARD";
			case EInputDeviceType.MOUSE:    return "MOUSE";
			case EInputDeviceType.GAMEPAD:  return "GAMEPAD";
		}

		return "UNKNOWN";
	}
}
