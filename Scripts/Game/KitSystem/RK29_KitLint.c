//------------------------------------------------------------------------------------------------
//! Boot-time config sweep: everything that reads RK29_KitSetup.conf and its catalogs, looking for
//! authoring mistakes the runtime would answer silently. Reads only, logs only, once, after
//! the loader is done.
//------------------------------------------------------------------------------------------------
class RK29_KitLint
{
	//------------------------------------------------------------------------------------------------
	//! Compositions and prefab reads come through the caches the *Facts classes and the offer
	//! keep, so this costs loads the first offer build would pay anyway.
	static void Run(notnull RK29_KitSetup setup)
	{
		array<RK29_ChoiceGroup> lists = {};
		array<string> homes = {};
		array<string> inlineWhere = {};
		RK29_LintContext.CollectAllLists(setup, lists, homes, inlineWhere);

		RK29_LintLists.ReportUnloadedContent(setup, lists, homes, inlineWhere);
		RK29_LintLists.VerifyItemTypes(setup, lists, homes, inlineWhere);
		map<string, ref array<RK29_WeaponDef>> attachmentReach = new map<string, ref array<RK29_WeaponDef>>();
		map<string, string> standsIn = new map<string, string>();
		map<string, ref array<string>> gunKinds = new map<string, ref array<string>>();
		RK29_LintAttachments.CollectAttachmentReach(setup, attachmentReach, standsIn, gunKinds);
		RK29_LintAttachments.VerifyAttachmentSeats(setup, attachmentReach, standsIn, gunKinds);
		RK29_LintAttachments.VerifyAttachmentGroups(setup);
		RK29_LintRosters.VerifySideGear(setup);
		RK29_LintRosters.VerifyWeaponSlots(setup, attachmentReach);
		RK29_LintOverrides.VerifySubstitutions(setup);
		RK29_LintOverrides.VerifySideSubstitutions(setup);
		RK29_LintRosters.VerifySideOptOuts(setup);
		RK29_LintOverrides.VerifyOverrideTargets(setup);
		RK29_LintRosters.VerifyKitLines(setup);
		RK29_LintRosters.VerifySpecialties(setup);
		RK29_LintRosters.VerifyDefaultKits(setup);
		RK29_LintOverrides.VerifyTargetsReached(setup);
		RK29_LintContents.VerifyContents(setup);
		RK29_LintLists.VerifyDuplicateEntries(setup, lists, homes, inlineWhere);
		RK29_LintLists.VerifyNoneEntries(setup, lists, homes, inlineWhere);
		RK29_LintLists.VerifyStarts(setup, lists, homes, inlineWhere);
		RK29_LintLists.VerifySorting(setup, lists, homes, inlineWhere);
		RK29_LintLists.VerifyBudgets(setup, lists, homes, inlineWhere);
		RK29_LintLists.VerifyFactionKeys(setup, lists, homes, inlineWhere);
		RK29_LintAmmo.VerifyAmmo(setup);
		RK29_LintNames.VerifyVersions(setup);
		RK29_LintOverrides.VerifyExclusions(setup);
		RK29_LintClothes.VerifyGarmentAttachments(setup, lists, homes, inlineWhere);
		RK29_LintClothes.VerifyGarmentRows(setup, lists, homes, inlineWhere);
		RK29_LintNames.VerifyWireIds(setup, lists, homes, inlineWhere);
		RK29_LintGearSets.VerifyGearSets(setup, lists, homes);
		RK29_LintNames.VerifyTags(setup, lists, homes, inlineWhere);
		RK29_LintAttachments.VerifyFitRules(setup, attachmentReach);
		RK29_LintClothes.VerifyGearRules(setup);
	}
}
