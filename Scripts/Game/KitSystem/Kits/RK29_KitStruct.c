//------------------------------------------------------------------------------------------------
//! One kit's identity and gear, as RK29_KitCapture, RK29_KitCompose and RK29_KitIssue fill it in.
//------------------------------------------------------------------------------------------------

class RK29_KitItemBatch
{
	//! Where it goes, best first.
	ref array<string> m_aPreferred;

	//! Lower keeps its place, higher gives way (RK29_CargoPlanner.PickVictim). Not a packing order.
	static const int KEEP_RANK_DEFAULT = 50;
	int m_iKeepRank = KEEP_RANK_DEFAULT;

	//! Never put on a named mount (RK29_ItemAlias.m_bCargoOnly).
	bool m_bCargoOnly;

	ref array<ResourceName> m_aPrefabs = {};
}

//------------------------------------------------------------------------------------------------
class RK29_KitStruct
{
	//! The kit's identity everywhere. Matches m_sLoadoutName in GM29_Kits.conf.
	string m_sKitName;

	string m_sFactionKey;

	//! loadout slot name -> prefab
	ref map<string, ResourceName> m_mClothing = new map<string, ResourceName>();

	//! equipment storage slot name -> prefab (WristwatchSlot, BinocularSlot)
	ref map<string, ResourceName> m_mEquipment = new map<string, ResourceName>();

	//! "<loadout slot>/<slot on that garment>" -> prefab (Hat/NVG). An empty prefab takes off what is there.
	ref map<string, ResourceName> m_mGarmentAttachments = new map<string, ResourceName>();

	//! weapon slot index -> prefab: 0 and 1 rifles, 2 the sidearm. Never grenades, which are items.
	ref map<int, ResourceName> m_mWeapons = new map<int, ResourceName>();

	ResourceName m_sPrimaryWeapon;

	ref array<ref RK29_KitItemBatch> m_aItems = {};

	//! Granted as character labels. From the composition and the specialty, never from a weapon choice.
	ref array<RK29_ETrait> m_aTraits = {};

	//! NONE washes the face.
	RK29_EFacePaint m_eFacePaint;

	//! Shared, read only. Do not store the BaseContainer instead: it dies with its resource, even while a ref
	//! Resource is held.
	ref SCR_UIInfo m_UIInfo;

	//------------------------------------------------------------------------------------------------
	RK29_KitStruct DeepCopy()
	{
		RK29_KitStruct c = new RK29_KitStruct();
		c.m_sKitName      = m_sKitName;
		c.m_sFactionKey   = m_sFactionKey;
		c.m_UIInfo        = m_UIInfo;
		c.m_sPrimaryWeapon = m_sPrimaryWeapon;
		c.m_eFacePaint    = m_eFacePaint;

		foreach (string slot, ResourceName res : m_mClothing)
			c.m_mClothing.Set(slot, res);

		foreach (RK29_ETrait trait : m_aTraits)
			c.m_aTraits.Insert(trait);

		foreach (string eqSlot, ResourceName eqRes : m_mEquipment)
			c.m_mEquipment.Set(eqSlot, eqRes);

		foreach (string attKey, ResourceName attRes : m_mGarmentAttachments)
			c.m_mGarmentAttachments.Set(attKey, attRes);

		foreach (int idx, ResourceName res : m_mWeapons)
			c.m_mWeapons.Set(idx, res);

		foreach (RK29_KitItemBatch batch : m_aItems)
		{
			RK29_KitItemBatch nb = new RK29_KitItemBatch();
			nb.m_aPreferred  = batch.m_aPreferred;
			nb.m_iKeepRank   = batch.m_iKeepRank;
			nb.m_bCargoOnly  = batch.m_bCargoOnly;
			foreach (ResourceName item : batch.m_aPrefabs)
				nb.m_aPrefabs.Insert(item);
			if (!nb.m_aPrefabs.IsEmpty())
				c.m_aItems.Insert(nb);
		}

		return c;
	}

	//------------------------------------------------------------------------------------------------
	static string GarmentSlotKey(string garmentSlot, string slot)
	{
		return garmentSlot + "/" + slot;
	}

	//------------------------------------------------------------------------------------------------
	static bool SplitGarmentSlotKey(string key, out string garmentSlot, out string slot)
	{
		int cut = key.IndexOf("/");
		if (cut <= 0 || cut >= key.Length() - 1)
			return false;
		garmentSlot = key.Substring(0, cut);
		slot = key.Substring(cut + 1, key.Length() - cut - 1);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! How many of one item a kit wears or carries. RK29_KitIssue builds it for RK29_KitCompose.EmitAmmo; it is
//! never authored.
class RK29_WeaponAmmo
{
	string m_sAlias;

	//! Set only on a worn row: the slot it goes to instead of a container.
	string m_sSlot;

	//! m_sSlot is a clothing slot, not one of the equipment slots.
	bool m_bClothing;

	//! Set only on a garment attachment: the loadout slot of the garment that m_sSlot is on.
	string m_sGarmentSlot;

	//! Wins over the alias.
	ResourceName m_sPrefab;

	//! "" where the alias has the type.
	string m_sType;

	int m_iCount = 1;
}
