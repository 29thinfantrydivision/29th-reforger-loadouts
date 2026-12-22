//------------------------------------------------------------------------------------------------
//! One place on the body cargo can go: a bag, or one named mount of a garment.
//------------------------------------------------------------------------------------------------
class RK29_CargoPlace
{
	//! What a container hangs on, said the way a preference list is authored ("bandages in the
	//! uniform"). Wire values - the .conf preference lists spell these strings out.
	static const string KIND_RIG = "rig";
	static const string KIND_PACK = "pack";
	static const string KIND_TROUSER = "trouser";
	static const string KIND_UNIFORM = "uniform";
	static const string KIND_OTHER = "other";

	//! PreferenceRank of a place the preference list never named: after every listed one, still usable.
	static const int UNLISTED = 99;

	BaseInventoryStorageComponent m_Storage;
	int m_iSlot = -1;       // the mount's slot, -1 for a bag
	int m_iPriority;        // the engine's storage priority
	string m_sKey;          // "<garment file>#<which of several>", and "/<slot>" for a mount
	string m_sKind;         // of the garment it hangs on, however deep

	//------------------------------------------------------------------------------------------------
	void RK29_CargoPlace(notnull BaseInventoryStorageComponent storage, string key, string kind,
		InventoryStorageSlot mount = null)
	{
		m_Storage = storage;
		m_iPriority = storage.GetPriority();
		m_sKey = key;
		m_sKind = kind;
		if (mount)
		{
			m_iSlot = mount.GetID();
			m_sKey += "/" + mount.GetSourceName();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A mount costs no cargo volume, and takes an item only when asked for by its slot.
	bool IsMount()
	{
		return m_iSlot != -1;
	}

	//------------------------------------------------------------------------------------------------
	bool Takes(ResourceName prefab)
	{
		return RK29_StorageFit.CanTake(prefab, m_Storage, m_iSlot);
	}

	//------------------------------------------------------------------------------------------------
	//! Outermost first, to pick between competing mounts: what hangs on the rig is visible and
	//! reachable, what sits inside a jacket is neither.
	int LayerRank()
	{
		if (m_sKind == KIND_RIG)
			return 0;
		if (m_sKind == KIND_PACK)
			return 1;
		if (m_sKind == KIND_UNIFORM)
			return 2;
		if (m_sKind == KIND_TROUSER)
			return 3;
		return 4;
	}

	//------------------------------------------------------------------------------------------------
	//! How well this place answers an authored preference list, lower is better. A word matches a
	//! kind, a named slot (FlashlightSlot, Etool), or any part of the key.
	int PreferenceRank(array<string> wanted)
	{
		if (!wanted)
			return UNLISTED;

		foreach (int rank, string word : wanted)
		{
			if (word != "" && (word == m_sKind || IsNamedBy(word)))
				return rank;
		}
		return UNLISTED;
	}

	//------------------------------------------------------------------------------------------------
	//! "suspenders/FlashlightSlot" pins the garment and the slot without the number in between, so it
	//! means that mount and not the jacket's.
	protected bool IsNamedBy(string word)
	{
		array<string> parts = {};
		word.Split("/", parts, true);
		foreach (string part : parts)
		{
			if (part != "" && !m_sKey.Contains(part))
				return false;
		}
		return true;
	}
}
