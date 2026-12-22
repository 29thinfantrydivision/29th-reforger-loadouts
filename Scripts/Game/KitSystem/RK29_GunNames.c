//------------------------------------------------------------------------------------------------
//! Every name a setting can call one gun by: its id, the gun it is a version of, and its kinds -
//! "tag." before its type, its tags and the tags that hold those, "list." before the gun lists of
//! RK29_FitRules.conf it is in. The only answer to "does this name mean this gun", so every setting
//! that names a gun takes the same.
class RK29_GunNames
{
	static const string TAG = "tag.";
	static const string LIST = "list.";

	protected string m_sId;
	protected string m_sVersionOf;
	protected ref array<string> m_aKinds = {};

	//------------------------------------------------------------------------------------------------
	void RK29_GunNames(notnull RK29_KitSetup setup, string weaponId)
	{
		m_sId = weaponId;
		RK29_WeaponDef def = setup.FindWeaponDef(weaponId);
		if (!def)
			return;

		m_sVersionOf = def.m_sVersionOf;
		array<string> tags = {};
		RK29_KitTags.GunTagsOf(def, tags);
		array<string> reaching = {};
		RK29_KitTags.CollectReaching(setup, tags, reaching);
		foreach (string tag : reaching)
			m_aKinds.Insert(TAG + tag);
		setup.FitRules().CollectListsHolding(this, m_aKinds);
	}

	//------------------------------------------------------------------------------------------------
	//! How closely a name points at this gun: 3 its own id, 2 the gun it is a version of, 1 a kind, 0
	//! not this gun.
	int Closeness(string name)
	{
		if (name == "")
			return 0;
		if (name == m_sId)
			return 3;
		if (name == m_sVersionOf)
			return 2;
		if (m_aKinds.Contains(name))
			return 1;
		return 0;
	}

	//------------------------------------------------------------------------------------------------
	bool Has(string name)
	{
		return Closeness(name) > 0;
	}

	//------------------------------------------------------------------------------------------------
	bool HasAny(array<string> names)
	{
		if (!names)
			return false;

		foreach (string name : names)
		{
			if (Has(name))
				return true;
		}
		return false;
	}
}
