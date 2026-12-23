//------------------------------------------------------------------------------------------------
//! A player's saved kits (presets), in $profile:RK29_KitPresets_v2.json. A new record shape gets a new file
//! and a converter from the one before, never a new VERSION: an older build then keeps reading and writing
//! its own file.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! One saved kit. A record in another format stays listed and can be deleted, but is never loaded, and is
//! written back exactly as it was read.
class RK29_KitPreset
{
	protected static const string TAGS_KEY = "tags=";
	protected static const string TAG_ON = "+";

	//! Trimmed and cut to length by RK29_KitPresetStorage.Save.
	string m_sName;

	string m_sKitName;

	//! An explicit answer for every group (RK29_SavedPicks.ExpandPicks), so a default moved in config cannot
	//! reach it.
	string m_sPicks;

	int m_iFormat;

	//! Trailing "key=value" fields this build does not know, written back as they were, so a new field needs
	//! no new file.
	ref array<string> m_aExtra = {};

	//! The record as read, for one in another format; "" otherwise.
	string m_sRaw;

	//------------------------------------------------------------------------------------------------
	bool FindExtra(string key, out string value)
	{
		value = "";
		foreach (string extra : m_aExtra)
		{
			if (!extra.StartsWith(key))
				continue;
			if (extra.Length() > key.Length())
				value = extra.Substring(key.Length(), extra.Length() - key.Length());
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	void SetExtra(string key, string value)
	{
		DropExtra(key);
		m_aExtra.Insert(key + value);
	}

	//------------------------------------------------------------------------------------------------
	void DropExtra(string key)
	{
		for (int i = m_aExtra.Count() - 1; i >= 0; i--)
		{
			if (m_aExtra[i].StartsWith(key))
				m_aExtra.RemoveOrdered(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! "smoke;night_vision;+anti_air": the tags off for the kit when it is saved, the ones off at start too, so
	//! that a start changed in config later is not taken for a changed kit. With a plus, one off at start that
	//! was switched on, which tells it from a tag made later.
	void RememberTags(notnull RK29_TagsOff off, notnull array<string> offAtStart)
	{
		array<string> names = {};
		off.CollectTags(names);
		foreach (string tag : offAtStart)
		{
			if (!off.Contains(tag))
				names.Insert(TAG_ON + tag);
		}
		SetExtra(TAGS_KEY, SCR_StringHelper.Join(RK29_TagRules.RULE_SEPARATOR, names));
	}

	//------------------------------------------------------------------------------------------------
	//! False for a kit saved before the tags were written.
	bool RecallTags(notnull RK29_TagsOff outOff, notnull array<string> outOn)
	{
		string wire;
		if (!FindExtra(TAGS_KEY, wire))
			return false;

		array<string> names = {};
		wire.Split(RK29_TagRules.RULE_SEPARATOR, names, true);
		foreach (string name : names)
		{
			if (name.StartsWith(TAG_ON))
				outOn.Insert(name.Substring(TAG_ON.Length(), name.Length() - TAG_ON.Length()));
			else
				outOff.Insert(name);
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Tells apart two kits with the same picks that were saved under other tags.
	string PicksAndTags()
	{
		string wire;
		if (!FindExtra(TAGS_KEY, wire))
			return m_sPicks;
		return m_sPicks + "|" + wire;
	}
}

//------------------------------------------------------------------------------------------------
//! A version and a flat list of records, because JsonApiStruct handles registered scalars and string arrays
//! by itself and nothing else.
class RK29_KitPresetFile : JsonApiStruct
{
	int m_iVersion;
	ref array<string> m_aRecords = {};

	//------------------------------------------------------------------------------------------------
	void RK29_KitPresetFile()
	{
		RegV("m_iVersion");
		RegV("m_aRecords");
	}
}

//------------------------------------------------------------------------------------------------
class RK29_KitPresetStorage
{
	protected ref array<ref RK29_KitPreset> m_aPresets = {};

	//! Records that could not be decoded. Written back, or the next write would erase them.
	protected ref array<string> m_aUndecodable = {};

	//! Never raise it: a new shape is a new PRESETS_FILE.
	static const int VERSION = 1;

	static const int PICKS_FORMAT = 2;

	//! Do not move this into a ModuleGameSettings. Joining or leaving a modded server takes the client
	//! through an instance without mods, which drops every mod's module when it reads the settings; the next
	//! settings save, and connecting is one, rewrites the file without it. Confirmed from console.log.
	//! RK29_KeybindPrefs exists for the same cause.
	protected static const string PRESETS_FILE = "$profile:RK29_KitPresets_v2.json";

	//! The older store, imported once when PRESETS_FILE does not exist, and never written.
	protected static const string V1_FILE = "$profile:RK29_KitPresets.json";
	protected static const int V1_PICKS_FORMAT = 1;

	//! Format, kit, picks, escaped name. "key=value" fields may follow.
	protected static const int RECORD_FIELDS = 4;

	//! The menu panel that lists them does not scroll. Records past the limit are kept but not listed.
	static const int MAX_PER_KIT = 12;

	static const int MAX_NAME_LENGTH = 24;

	//! Loading waits for the kit setup, which the import needs.
	protected bool m_bLoaded;

	//! Our own file exists and did not read, so nothing may be written over it.
	protected bool m_bReadOnly;

	protected static ref RK29_KitPresetStorage s_Instance;

	//------------------------------------------------------------------------------------------------
	static RK29_KitPresetStorage GetInstance()
	{
		if (!s_Instance)
			s_Instance = new RK29_KitPresetStorage();

		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//! The live objects, not copies. At most MAX_PER_KIT, the first saved.
	void PresetsFor(string kitName, notnull array<RK29_KitPreset> outPresets)
	{
		outPresets.Clear();

		if (kitName == "" || !EnsureLoaded())
			return;

		foreach (RK29_KitPreset preset : m_aPresets)
		{
			if (preset && preset.m_sKitName == kitName && outPresets.Count() < MAX_PER_KIT)
				outPresets.Insert(preset);
		}
	}

	//------------------------------------------------------------------------------------------------
	RK29_KitPreset Find(string kitName, string name)
	{
		int index = IndexOf(kitName, name);
		if (index < 0)
			return null;

		return m_aPresets[index];
	}

	//------------------------------------------------------------------------------------------------
	static bool LoadsAs(RK29_KitPreset preset, string picksWire)
	{
		if (!CanLoad(preset))
			return false;
		if (preset.m_sPicks == picksWire)
			return true;

		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		return setup && picksWire != "" && RK29_SavedPicks.CachedExpandedWire(
			setup.m_Kits.Find(preset.m_sKitName), setup, preset.m_sPicks) == picksWire;
	}

	//------------------------------------------------------------------------------------------------
	//! `likely` if that saved kit loads as these picks, else the one holding exactly them, else one that loads
	//! as them, so an outdated kit keeps its name when applied. The first of two equal ones; "" for none.
	string NameForPicks(string kitName, string picksWire, string likely = "")
	{
		if (kitName == "" || picksWire == "" || !EnsureLoaded())
			return "";

		if (LoadsAs(Find(kitName, likely), picksWire))
			return likely;

		foreach (RK29_KitPreset preset : m_aPresets)
		{
			if (preset && preset.m_sKitName == kitName && preset.m_sPicks == picksWire
				&& CanLoad(preset))
				return preset.m_sName;
		}

		foreach (RK29_KitPreset preset : m_aPresets)
		{
			if (preset && preset.m_sKitName == kitName && LoadsAs(preset, picksWire))
				return preset.m_sName;
		}

		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! An existing name is overwritten in place and keeps the fields this build does not know. False, with
	//! nothing changed, for a blank name, a full list or a read-only store. A long name is cut, so two that
	//! differ only after the cut are one. `tagsOff` are the tags the picks were made under.
	bool Save(string kitName, string name, string picksWire, notnull RK29_TagsOff tagsOff)
	{
		if (kitName == "" || !EnsureWritable())
			return false;

		// Trim returns a new string and leaves name as it is
		string trimmed = name.Trim();
		if (trimmed == "")
			return false;

		if (trimmed.Length() > MAX_NAME_LENGTH)
			trimmed = trimmed.Substring(0, MAX_NAME_LENGTH);

		int index = IndexOf(kitName, trimmed);
		if (index < 0 && CountFor(kitName) >= MAX_PER_KIT)
		{
			Print(string.Format("[RK29] kit presets: '%1' already holds %2 presets"
				+ " - delete one before saving another", kitName, MAX_PER_KIT), LogLevel.NORMAL);
			return false;
		}

		RK29_KitPreset preset = new RK29_KitPreset();
		preset.m_sName = trimmed;
		preset.m_sKitName = kitName;
		preset.m_sPicks = picksWire;
		preset.m_iFormat = PICKS_FORMAT;

		if (index >= 0)
		{
			if (m_aPresets[index].m_sRaw == "")
				preset.m_aExtra = m_aPresets[index].m_aExtra;
			m_aPresets.Set(index, preset);
		}
		else
		{
			m_aPresets.Insert(preset);
		}

		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		if (setup)
			preset.RememberTags(tagsOff, setup.OffAtStartTags());

		WriteToStorage();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! "" when the saved kit has none, does not exist or is in another format.
	string QuickBarOf(string kitName, string name)
	{
		int index = IndexOf(kitName, name);
		if (index < 0 || m_aPresets[index].m_sRaw != "")
			return "";

		string bar;
		m_aPresets[index].FindExtra(RK29_QuickBar.EXTRA_KEY, bar);
		return bar;
	}

	//------------------------------------------------------------------------------------------------
	//! An empty value removes the quick bar.
	bool SetQuickBar(string kitName, string name, string value)
	{
		if (!EnsureWritable())
			return false;

		int index = IndexOf(kitName, name);
		if (index < 0 || m_aPresets[index].m_sRaw != "")
			return false;

		if (value == "")
			m_aPresets[index].DropExtra(RK29_QuickBar.EXTRA_KEY);
		else
			m_aPresets[index].SetExtra(RK29_QuickBar.EXTRA_KEY, value);

		WriteToStorage();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! newPos is a place in this kit's own list, not in m_aPresets, which all kits share. The indices are
	//! read again after the removal, which shifts every later one down.
	bool Reorder(string kitName, string name, int newPos)
	{
		if (!EnsureWritable())
			return false;

		array<int> indices = {};
		KitIndices(kitName, indices);

		int from = -1;
		foreach (int i, int flat : indices)
		{
			if (m_aPresets[flat].m_sName == name)
			{
				from = i;
				break;
			}
		}

		if (from < 0)
			return false;

		if (newPos < 0)
			newPos = 0;
		if (newPos > indices.Count() - 1)
			newPos = indices.Count() - 1;
		if (newPos == from)
			return false;

		RK29_KitPreset moved = m_aPresets[indices[from]];
		m_aPresets.RemoveOrdered(indices[from]);

		KitIndices(kitName, indices);
		if (indices.IsEmpty())
			m_aPresets.Insert(moved);			// unreachable: a lone preset cannot move off itself
		else if (newPos < indices.Count())
			m_aPresets.InsertAt(moved, indices[newPos]);
		else
			m_aPresets.InsertAt(moved, indices[indices.Count() - 1] + 1);

		WriteToStorage();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void KitIndices(string kitName, notnull array<int> outIndices)
	{
		outIndices.Clear();

		if (kitName == "")
			return;

		foreach (int i, RK29_KitPreset preset : m_aPresets)
		{
			if (preset && preset.m_sKitName == kitName)
				outIndices.Insert(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! RemoveOrdered, not Remove: that moves the last element into the hole, and the order is the one the
	//! menu lists.
	bool Delete(string kitName, string name)
	{
		if (!EnsureWritable())
			return false;

		int index = IndexOf(kitName, name);
		if (index < 0)
			return false;

		m_aPresets.RemoveOrdered(index);
		WriteToStorage();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Ask before parsing: a saved kit in another format is still listed.
	static bool CanLoad(RK29_KitPreset preset)
	{
		if (!preset)
			return false;

		return preset.m_iFormat == PICKS_FORMAT;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountFor(string kitName)
	{
		if (kitName == "")
			return 0;

		int count = 0;
		foreach (RK29_KitPreset preset : m_aPresets)
		{
			if (preset && preset.m_sKitName == kitName)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected int IndexOf(string kitName, string name)
	{
		if (kitName == "" || name == "" || !EnsureLoaded())
			return -1;

		foreach (int i, RK29_KitPreset preset : m_aPresets)
		{
			if (preset && preset.m_sKitName == kitName && preset.m_sName == name)
				return i;
		}

		return -1;
	}

	//------------------------------------------------------------------------------------------------
	//! False only while an import still waits for the kit setup; callers then answer as if nothing were
	//! saved.
	protected bool EnsureLoaded()
	{
		if (m_bLoaded)
			return true;

		if (RK29_ProfileFile.Exists(new RK29_KitPresetFile(), PRESETS_FILE))
		{
			ReadOwnFile();
			m_bLoaded = true;
			return true;
		}

		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		if (!setup)
			return false;

		m_bLoaded = true;
		ImportOlder(setup);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool IsReadOnly()
	{
		return m_bReadOnly;
	}

	//------------------------------------------------------------------------------------------------
	protected bool EnsureWritable()
	{
		if (!EnsureLoaded())
			return false;

		if (m_bReadOnly)
		{
			Print("[RK29] kit presets: " + PRESETS_FILE + " could not be read this session - saved"
				+ " kits are read-only until it is fixed or removed", LogLevel.WARNING);
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A file that does not read makes the store read-only for the session: writing would erase what is in
	//! it, and importing again would bring back kits the player has deleted.
	protected void ReadOwnFile()
	{
		RK29_KitPresetFile file = new RK29_KitPresetFile();
		if (!RK29_ProfileFile.Read(file, PRESETS_FILE) || file.m_iVersion != VERSION)
		{
			m_bReadOnly = true;
			Print("[RK29] kit presets: " + PRESETS_FILE + " exists but could not be read - saved kits"
				+ " are read-only this session and the file is left as it is", LogLevel.WARNING);
			return;
		}

		if (!file.m_aRecords)
			return;

		foreach (string record : file.m_aRecords)
		{
			RK29_KitPreset preset = DecodeRecord(record);
			if (preset)
				m_aPresets.Insert(preset);
			else
				m_aUndecodable.Insert(record);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Runs only while our own file does not exist. The older file is never written, so the build that owns
	//! it keeps working.
	protected void ImportOlder(notnull RK29_KitSetup setup)
	{
		if (!FileIO.FileExists(V1_FILE))
			return;

		RK29_KitPresetFile file = new RK29_KitPresetFile();
		if (!file.LoadFromFile(V1_FILE) || file.m_iVersion != 1 || !file.m_aRecords)
		{
			Print("[RK29] kit presets: " + V1_FILE + " could not be read - nothing imported",
				LogLevel.WARNING);
			return;
		}

		foreach (string record : file.m_aRecords)
		{
			RK29_KitPreset preset = ConvertV1Record(record, setup);
			if (preset)
				m_aPresets.Insert(preset);
			else
				m_aUndecodable.Insert(record);
		}

		Print(string.Format("[RK29] kit presets: imported %1 record(s) from %2 into %3",
			file.m_aRecords.Count(), V1_FILE, PRESETS_FILE), LogLevel.NORMAL);
		WriteToStorage();
	}

	//------------------------------------------------------------------------------------------------
	//! v1 record "1|kitName|picks|name", name last and unescaped. Null when it does not decode; one of
	//! another format or of a kit this config does not have is carried as it was, since it cannot be
	//! expanded.
	protected static RK29_KitPreset ConvertV1Record(string record, notnull RK29_KitSetup setup)
	{
		array<string> parts = {};
		record.Split("|", parts, false);
		if (parts.Count() < RECORD_FIELDS)
			return null;

		string name = parts[RECORD_FIELDS - 1];
		for (int i = RECORD_FIELDS; i < parts.Count(); i++)
			name += "|" + parts[i];

		if (name == "" || parts[1] == "")
			return null;

		RK29_KitPreset preset = new RK29_KitPreset();
		preset.m_iFormat = parts[0].ToInt();
		preset.m_sKitName = parts[1];
		preset.m_sPicks = parts[2];
		preset.m_sName = name;

		RK29_SideKit sideKit = setup.m_Kits.Find(preset.m_sKitName);
		if (preset.m_iFormat != V1_PICKS_FORMAT || !sideKit)
		{
			preset.m_sRaw = record;
			return preset;
		}

		array<ref RK29_ChoicePick> old = {};
		RK29_ChoicePicks.ParsePicks(preset.m_sPicks, old);

		array<ref RK29_ResolvedGroup> offer = RK29_OfferBuilder.Build(sideKit, setup, old).m_aGroups;

		array<ref RK29_ChoicePick> full = {};
		RK29_SavedPicks.ExpandPicks(offer, old, full);

		// the old picks go back over the expansion: otherwise today's fallback would replace a pick the
		// config no longer honors, and DiffOf would call the kit unchanged. Picks for groups not
		// offered are dropped
		foreach (RK29_ChoicePick pick : old)
		{
			if (!pick)
				continue;

			RK29_ResolvedGroup g = RK29_KitOffer.FindGroup(offer, pick.m_sGroup);
			if (!g)
				continue;

			bool counted = !g.m_bLoaded && !g.IsWeaponGroup() && !g.IsAttachmentGroup()
				&& g.m_eKind != RK29_EChoiceKind.EXCLUSIVE;
			for (int j = full.Count() - 1; j >= 0; j--)
			{
				if (full[j].m_sGroup == pick.m_sGroup && (!counted || full[j].m_sEntry == pick.m_sEntry))
					full.RemoveOrdered(j);
			}
			full.Insert(pick);
		}

		preset.m_sPicks = RK29_ChoicePicks.EncodePicks(full);
		preset.m_iFormat = PICKS_FORMAT;
		return preset;
	}

	//------------------------------------------------------------------------------------------------
	protected void WriteToStorage()
	{
		if (m_bReadOnly)
			return;

		RK29_KitPresetFile file = new RK29_KitPresetFile();
		file.m_iVersion = VERSION;

		foreach (RK29_KitPreset preset : m_aPresets)
		{
			if (preset)
				file.m_aRecords.Insert(EncodeRecord(preset));
		}

		foreach (string raw : m_aUndecodable)
			file.m_aRecords.Insert(raw);

		if (!RK29_ProfileFile.Write(file, PRESETS_FILE))
		{
			Print("[RK29] kit presets: could not write " + PRESETS_FILE
				+ " - presets are session-only", LogLevel.WARNING);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! "2|kitName|picks|name[|key=value]...". RK29_KitLint refuses a "|" in every authored name; the typed
	//! name is escaped instead.
	protected static string EncodeRecord(notnull RK29_KitPreset preset)
	{
		if (preset.m_sRaw != "")
			return preset.m_sRaw;

		string record = preset.m_iFormat.ToString() + "|" + preset.m_sKitName + "|" + preset.m_sPicks
			+ "|" + EscapeName(preset.m_sName);
		foreach (string extra : preset.m_aExtra)
			record += "|" + extra;

		return record;
	}

	//------------------------------------------------------------------------------------------------
	//! Null for anything that is not a record at all. Split must keep empty fields: picks can be empty, and
	//! skipping it would shift every field after it.
	protected static RK29_KitPreset DecodeRecord(string record)
	{
		array<string> parts = {};
		record.Split("|", parts, false);
		if (parts.Count() < RECORD_FIELDS)
			return null;

		string name = UnescapeName(parts[RECORD_FIELDS - 1]);
		if (name == "" || parts[1] == "")
			return null;

		RK29_KitPreset preset = new RK29_KitPreset();
		preset.m_iFormat = parts[0].ToInt();
		preset.m_sKitName = parts[1];
		preset.m_sPicks = parts[2];
		preset.m_sName = name;

		if (preset.m_iFormat != PICKS_FORMAT)
		{
			preset.m_sRaw = record;
			return preset;
		}

		for (int i = RECORD_FIELDS; i < parts.Count(); i++)
		{
			if (parts[i] != "")
				preset.m_aExtra.Insert(parts[i]);
		}

		return preset;
	}

	//------------------------------------------------------------------------------------------------
	//! "%" first, so the "%" an escape writes is never escaped again.
	protected static string EscapeName(string name)
	{
		string escaped = name;
		escaped.Replace("%", "%25");
		escaped.Replace("|", "%7C");
		return escaped;
	}

	//------------------------------------------------------------------------------------------------
	//! "%7C" before "%25", or a typed "%7C" (stored as "%257C") would come back as "|".
	protected static string UnescapeName(string escaped)
	{
		string name = escaped;
		name.Replace("%7C", "|");
		name.Replace("%25", "%");
		return name;
	}
}
