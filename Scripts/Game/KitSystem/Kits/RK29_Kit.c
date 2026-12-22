//------------------------------------------------------------------------------------------------
//! A kit as boot settled it. RK29_KitRegistry makes one for each kit, once.
//------------------------------------------------------------------------------------------------
class RK29_Kit
{
	string m_sName;
	string m_sFactionKey;

	//! Its place in the kit index, which is what the counts and a dressed body carry.
	int m_iIndex;

	//! Its line in the roster. Null for a deploy row no roster holds: counted and stamped, never
	//! offered.
	RK29_SideKit m_SideKit;

	//! The composition before any choice. Picks are always laid over this, never over m_Standard, or
	//! a gun's ammo stacks twice.
	ref RK29_KitStruct m_Base;

	//! m_Base with every choice at its default.
	ref RK29_KitStruct m_Standard;

	//! Magnified sights with every choice at its default, -1 until counted; kept by RK29_KitCounts.
	int m_iMagnified = -1;

	protected ref RK29_KitUIInfo m_Info;

	//------------------------------------------------------------------------------------------------
	//! Whether a player of its side may ask for it.
	bool IsOffered()
	{
		return m_SideKit != null;
	}

	//------------------------------------------------------------------------------------------------
	//! Null for a kit no roster holds.
	RK29_KitOffer Offer(notnull RK29_KitSetup setup, array<ref RK29_ChoicePick> picks)
	{
		if (!m_SideKit)
			return null;
		return RK29_OfferBuilder.Build(m_SideKit, setup, picks);
	}

	//------------------------------------------------------------------------------------------------
	RK29_ResolvedKit Resolve(notnull RK29_KitSetup setup, array<ref RK29_ChoicePick> picks)
	{
		RK29_KitOffer offer = Offer(setup, picks);
		return RK29_KitIssue.Resolve(m_Base, offer);
	}

	//------------------------------------------------------------------------------------------------
	//! The name players read: the roster's, else the kit name without its "29th <SIDE> - ".
	string Label()
	{
		if (m_SideKit && m_SideKit.m_sDisplayName != "")
			return m_SideKit.m_sDisplayName;

		int dash = m_sName.IndexOf("- ");
		if (dash >= 0)
			return m_sName.Substring(dash + 2, m_sName.Length() - dash - 2);
		return m_sName;
	}

	//------------------------------------------------------------------------------------------------
	//! One for every body wearing this kit, held here because SetInfoInstance keeps only a weak
	//! reference.
	RK29_KitUIInfo Info()
	{
		if (!m_Info)
			m_Info = RK29_KitUIInfo.RK29_Create(m_Standard);
		return m_Info;
	}
}
