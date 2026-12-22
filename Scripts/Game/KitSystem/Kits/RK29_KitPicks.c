//------------------------------------------------------------------------------------------------
//! What a player picked, and the orders for each gun that come of it.
//------------------------------------------------------------------------------------------------

//! Which entry of a group, and how many where counts apply.
class RK29_ChoicePick
{
	string m_sGroup;
	string m_sEntry; // "" on an allow-empty EXCLUSIVE group = deliberately bare
	int m_iCount = 1;
}

//------------------------------------------------------------------------------------------------
//! What one muzzle starts with. An empty m_sPrefab is an order to clear it, since a gun arrives with its
//! prefab's magazine. On a loader's order m_sPrefab only names the round's type and is never spawned.
class RK29_LoadedPick
{
	ResourceName m_sPrefab;
	bool m_bUnderbarrel;
	ref RK29_WeaponLoader m_Loader; // set = this order is the gun's loader's, carried out by its Seat
	int m_iRounds;                  // a loader's order: how many rounds go into the gun
	ref array<ResourceName> m_aSequence;
}

//------------------------------------------------------------------------------------------------
//! One answered attachment group and the gun it is for. An empty m_sPrefab takes off what is on the seat that
//! m_sProbe names by a prefab fitting there. With no probe either, it is the irons-only order and means the
//! weapon's sight seat.
class RK29_AttachmentOrder
{
	//! For the log only. "" for a group no gun brings and for the irons-only order.
	string m_sOwnerWeaponId;

	int m_iOwnerSlot;

	ResourceName m_sPrefab; // empty = evict whatever the probe's seat holds
	ResourceName m_sProbe;  // the seat this order speaks for, named by a prefab
}
