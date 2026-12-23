//------------------------------------------------------------------------------------------------
//! Which saved kit each kit was last applied from, in $profile:RK29_KitLastUsed.json. Stores the name, not
//! the picks: a saved kit edited since is used as it reads now, and a deleted one is not used. Picks that no
//! saved kit holds clear the record.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! What WireFor made of a kit's record. All below RETAGGED are a remembered kit the player did not get.
enum RK29_ELastUsedStatus
{
	NONE,			// nothing remembered for this kit
	SEEDED,			// the wire answered is the saved kit, as saved
	RETAGGED,		// the wire answered is the saved kit as the tags on now give it
	MISSING,		// the remembered name is no longer a saved kit (deleted or renamed)
	UNREADABLE,		// saved in a dialect this build cannot read
	OUTDATED,		// the kit itself has changed since it was saved
	SHORT_POOL,		// a pool is under its minimum, which Apply would refuse
}

//------------------------------------------------------------------------------------------------
//! One record is "kitName|presetName".
class RK29_KitLastUsedFile : JsonApiStruct
{
	int m_iVersion;
	ref array<string> m_aRecords = {};

	//------------------------------------------------------------------------------------------------
	void RK29_KitLastUsedFile()
	{
		RegV("m_iVersion");
		RegV("m_aRecords");
	}
}

//------------------------------------------------------------------------------------------------
//! Every applied kit rewrites the file, so the record survives a client that never shuts down cleanly.
//------------------------------------------------------------------------------------------------
class RK29_KitLastUsedStore
{
	//! Kit name -> saved kit name. No record means the kit's own defaults.
	protected ref map<string, string> m_mPresets = new map<string, string>();

	//! The saved kit the player pressed Apply on, until the server's answer.
	protected string m_sApplyingKit;
	protected string m_sApplyingPreset;

	//! A file of another version is discarded: that costs one session's convenience.
	static const int VERSION = 2;

	protected static const string STORE_FILE = "$profile:RK29_KitLastUsed.json";

	protected static const int RECORD_FIELDS = 2;

	protected static ref RK29_KitLastUsedStore s_Instance;

	//------------------------------------------------------------------------------------------------
	static RK29_KitLastUsedStore GetInstance()
	{
		if (!s_Instance)
			s_Instance = new RK29_KitLastUsedStore();

		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	void RK29_KitLastUsedStore()
	{
		ReadFromStorage();
	}

	//------------------------------------------------------------------------------------------------
	//! picksWire is what the server settled on. An empty one is ignored, never read as "cleared": only the
	//! server's own default sends it (RK29_PlayerKits.SelectionForSpawn_S), which is what happens when a
	//! remembered kit was not used, and that must not erase the record. Where several saved kits load as these
	//! picks it is the one applied from the menu, else the one remembered already.
	void Mark(string kitName, string picksWire)
	{
		if (kitName == "" || picksWire == "")
			return;

		RK29_KitPresetStorage presets = RK29_KitPresetStorage.GetInstance();
		if (!presets)
			return;

		string likely = PresetOf(kitName);
		// an answer to an earlier apply leaves it for its own
		if (m_sApplyingKit == kitName
			&& RK29_KitPresetStorage.LoadsAs(presets.Find(kitName, m_sApplyingPreset), picksWire))
		{
			likely = m_sApplyingPreset;
			// used once, or a later answer would undo a save made since
			NoteApplying("", "");
		}
		MarkPreset(kitName, presets.NameForPicks(kitName, picksWire, likely));
	}

	//------------------------------------------------------------------------------------------------
	//! presetName is "" when no saved kit holds the picks.
	void NoteApplying(string kitName, string presetName)
	{
		m_sApplyingKit = kitName;
		m_sApplyingPreset = presetName;
	}

	//------------------------------------------------------------------------------------------------
	//! An apply the last world never answered.
	static void ForgetApplying()
	{
		if (s_Instance)
			s_Instance.NoteApplying("", "");
	}

	//------------------------------------------------------------------------------------------------
	//! "" for none.
	string PresetOf(string kitName)
	{
		return m_mPresets.Get(kitName);
	}

	//------------------------------------------------------------------------------------------------
	//! For saving the kit already worn, where the name is known. An empty presetName forgets the kit.
	void MarkPreset(string kitName, string presetName)
	{
		if (kitName == "")
			return;

		if (presetName == "")
		{
			if (!m_mPresets.Contains(kitName))
				return;

			m_mPresets.Remove(kitName);
			WriteToStorage();
			return;
		}

		string held;
		if (m_mPresets.Find(kitName, held) && held == presetName)
			return;

		m_mPresets.Set(kitName, presetName);
		WriteToStorage();
	}

	//------------------------------------------------------------------------------------------------
	//! The picks of the saved kit last applied, or "" with outStatus saying why; "" means the kit's own
	//! defaults. A kit that has itself changed is not answered: that would change the player's gear without
	//! a word. One that only other tags change is, and the caller says so.
	string WireFor(string kitName, out RK29_ELastUsedStatus outStatus, out string outPresetName)
	{
		outStatus = RK29_ELastUsedStatus.NONE;
		outPresetName = "";

		if (kitName == "")
			return "";

		string presetName;
		if (!m_mPresets.Find(kitName, presetName))
			return "";

		outPresetName = presetName;
		outStatus = RK29_ELastUsedStatus.MISSING;

		RK29_KitPresetStorage presets = RK29_KitPresetStorage.GetInstance();
		if (!presets)
			return "";

		RK29_KitPreset preset = presets.Find(kitName, presetName);
		if (!preset)
			return "";

		outStatus = RK29_ELastUsedStatus.UNREADABLE;
		if (!RK29_KitPresetStorage.CanLoad(preset))
			return "";

		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		RK29_SideKit sideKit;
		if (setup)
			sideKit = setup.m_Kits.Find(kitName);

		outStatus = RK29_ELastUsedStatus.OUTDATED;
		RK29_SavedKitDiff diff = RK29_SavedPicks.DiffOf(sideKit, setup, preset);
		if (!diff || diff.m_eKind == RK29_ESavedKitDiff.CONFIG)
			return "";

		array<ref RK29_ChoicePick> picks = {};
		RK29_ChoicePicks.ParsePicks(preset.m_sPicks, picks);
		outStatus = RK29_ELastUsedStatus.SHORT_POOL;
		RK29_KitOffer offer = RK29_OfferBuilder.Build(sideKit, setup, picks);
		if (offer.FirstUnderMinGroup() != "")
			return "";

		if (diff.m_eKind == RK29_ESavedKitDiff.TAGS)
		{
			outStatus = RK29_ELastUsedStatus.RETAGGED;
			return RK29_SavedPicks.CachedExpandedWire(sideKit, setup, preset.m_sPicks);
		}

		outStatus = RK29_ELastUsedStatus.SEEDED;
		return preset.m_sPicks;
	}

	//------------------------------------------------------------------------------------------------
	//! The file can be edited by hand, so a malformed record is dropped. A name with no saved kit is kept: a
	//! preset file that failed to load once must not cost the record.
	protected void ReadFromStorage()
	{
		RK29_KitLastUsedFile file = new RK29_KitLastUsedFile();
		if (!RK29_ProfileFile.Read(file, STORE_FILE))
		{
			RK29_Log.Trace("[RK29] last-used kits: " + STORE_FILE + " did not load - starting empty"
				+ " (first run, or the file is unreadable)");
			return;
		}

		if (file.m_iVersion != VERSION)
		{
			Print(string.Format("[RK29] last-used kits: %1 is file version %2 and this build writes"
				+ " %3 - stored kits discarded", STORE_FILE, file.m_iVersion, VERSION),
				LogLevel.NORMAL);
			return;
		}

		if (!file.m_aRecords)
			return;

		bool dropped = false;
		foreach (string record : file.m_aRecords)
		{
			string kitName, presetName;
			if (!DecodeRecord(record, kitName, presetName))
			{
				dropped = true;
				continue;
			}

			m_mPresets.Set(kitName, presetName);
		}

		if (dropped)
		{
			Print("[RK29] last-used kits: " + STORE_FILE + " held unusable records - they were"
				+ " dropped on load", LogLevel.NORMAL);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void WriteToStorage()
	{
		RK29_KitLastUsedFile file = new RK29_KitLastUsedFile();
		file.m_iVersion = VERSION;

		for (int i = 0, count = m_mPresets.Count(); i < count; i++)
			file.m_aRecords.Insert(EncodeRecord(m_mPresets.GetKey(i), m_mPresets.GetElement(i)));

		if (!RK29_ProfileFile.Write(file, STORE_FILE))
		{
			Print("[RK29] last-used kits: could not write " + STORE_FILE
				+ " - kits are session-only", LogLevel.WARNING);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The saved kit's name goes last: it is the one typed field and may hold a "|".
	protected static string EncodeRecord(string kitName, string presetName)
	{
		return kitName + "|" + presetName;
	}

	//------------------------------------------------------------------------------------------------
	//! The name is rejoined, since a "|" in it splits it too. Split must keep empty fields, or later ones
	//! shift.
	protected static bool DecodeRecord(string record, out string kitName, out string presetName)
	{
		kitName = "";
		presetName = "";

		array<string> parts = {};
		record.Split("|", parts, false);
		if (parts.Count() < RECORD_FIELDS)
			return false;

		string name = parts[RECORD_FIELDS - 1];
		for (int i = RECORD_FIELDS; i < parts.Count(); i++)
			name += "|" + parts[i];

		if (name == "" || parts[0] == "")
			return false;

		kitName = parts[0];
		presetName = name;
		return true;
	}
}
