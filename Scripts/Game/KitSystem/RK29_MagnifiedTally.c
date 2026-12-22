//------------------------------------------------------------------------------------------------
//! How many magnified sights a kit is carrying, for the briefing count.
//------------------------------------------------------------------------------------------------
class RK29_MagnifiedTally
{
	//------------------------------------------------------------------------------------------------
	//! How many magnified optics a kit seats under these picks - a count, not a flag. Null picks
	//! are answered by the offered groups' defaults. Counted per weapon SLOT, not per group:
	//! several groups can offer glass for one seat, and OR-ing them onto the seat stops one rail
	//! counting twice. Whether a seat's glass counts is IsMagnifiedEntry's answer and only its.
	//!
	//! Pure but for the tags - sideKit and setup are loaded config, the picks are the caller's, and
	//! nothing body-side is read - which is what lets both callers cache the answer.
	//!
	//! The one runtime state BuildOffer reads is the kit tags, and a tag switch empties both caches
	//! (ForgetOffers, RK29_KitManager.OnTagsChanged). DO NOT make it read anything else at runtime -
	//! a live entity, a game mode setting: nothing else clears them, and a cache that lies is caught
	//! only by the verification sweep, and by nothing once it is off.
	//!
	//! outOffered says whether the kit offered anything to count at all, and EVERY caller that
	//! keeps the answer must gate on it. False marks a nothing-to-count zero - no kit, no setup,
	//! or an empty offer - which no cache may keep: an empty offer is also what a kit whose
	//! composition failed to LOAD answers with, and RK29_KitCompose.LoadComposition caches
	//! successes only, so every other reader of that kit retries and would see a later success
	//! while a frozen zero outlived the failure. True with a zero count is the honest "this kit
	//! seats no magnified glass" and is kept like any other answer.
	static int MagnifiedCount(RK29_SideKit sideKit, RK29_KitSetup setup,
		array<ref RK29_ChoicePick> picks, out bool outOffered)
	{
		outOffered = false;
		if (!sideKit || !setup)
			return 0;

		array<ref RK29_ResolvedGroup> offer = {};
		RK29_OfferBuilder.BuildOffer(sideKit, setup, picks, offer);
		if (offer.IsEmpty())
			return 0;

		outOffered = true;

		// an optics group names its owner by weapon id and a seat is a body slot, so both go
		// through one walk
		map<string, int> groupSlots = new map<string, int>();
		map<string, int> weaponIdSlots = new map<string, int>();
		RK29_WeaponClaims.BuildWeaponSlotMap(offer, picks, setup, groupSlots, weaponIdSlots);

		array<int> magnifiedSlots = {};
		foreach (RK29_ResolvedGroup g : offer)
		{
			if (!g || !g.m_bIsOpticsPoint)
				continue;

			int slot;
			if (!RK29_WeaponClaims.CoveredSlotOf(g, weaponIdSlots, slot))
				continue;
			if (magnifiedSlots.Contains(slot))
				continue;

			// the apply's read: a pick naming a blocked glass seats the default, not that glass
			RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, picks);
			if (!chosen)
				continue;

			if (RK29_KitResolve.IsMagnifiedEntry(setup, g, chosen))
				magnifiedSlots.Insert(slot);
		}

		return magnifiedSlots.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! MagnifiedCount at the authored defaults, cached per kit for the session - s_mStandardMagnified
	//! states why only this one is cached here. The answer for every player who never opened the
	//! picker, which is most of them on the first pass of a briefing.
	static int StandardMagnifiedCount(RK29_SideKit sideKit, RK29_KitSetup setup, out bool outOffered)
	{
		outOffered = false;
		if (!sideKit || !setup)
			return 0;

		int known;
		if (RK29_OfferCache.s_mStandardMagnified.Find(sideKit.m_sKitName, known))
		{
			// only an offered answer is ever cached, so a hit is one by construction
			outOffered = true;
			return known;
		}

		bool offered;
		int standard = MagnifiedCount(sideKit, setup, null, offered);
		outOffered = offered;
		if (offered)
			RK29_OfferCache.s_mStandardMagnified.Set(sideKit.m_sKitName, standard);

		return standard;
	}

	//------------------------------------------------------------------------------------------------
	//! The defaults re-derived with the cache bypassed, for the count sweep's verification pass.
	//! outCached is what the entry held, -1 where it held nothing; the entry is repaired to the
	//! fresh answer before this returns, so a poisoned kit heals on the very sweep that reports
	//! it. Says nothing itself - the caller is the half that knows which player this was asked
	//! for.
	static int VerifyStandardMagnified(RK29_SideKit sideKit, RK29_KitSetup setup, out int outCached,
		out bool outOffered)
	{
		outCached = -1;
		outOffered = false;
		if (!sideKit || !setup)
			return 0;

		int known;
		if (RK29_OfferCache.s_mStandardMagnified.Find(sideKit.m_sKitName, known))
			outCached = known;

		bool offered;
		int fresh = MagnifiedCount(sideKit, setup, null, offered);
		outOffered = offered;
		if (offered)
			RK29_OfferCache.s_mStandardMagnified.Set(sideKit.m_sKitName, fresh);

		return fresh;
	}
}
