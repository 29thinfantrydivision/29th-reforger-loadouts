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
		RK29_LintReport.Begin();
		RK29_LintRun run = RK29_LintRun.Of(setup);
		RK29_LintReach reach = RK29_LintAttachments.CollectReach(run);

		RK29_LintLists.ReportUnloadedContent(run);
		RK29_LintLists.VerifyItemTypes(run);
		RK29_LintAttachments.VerifyAttachmentSeats(run, reach);
		RK29_LintAttachments.VerifyAttachmentGroups(run);
		RK29_LintRosters.VerifySideGear(run);
		RK29_LintRosters.VerifyWeaponSlots(run, reach);
		RK29_LintOverrides.VerifySubstitutions(run);
		RK29_LintOverrides.VerifySideSubstitutions(run);
		RK29_LintRosters.VerifySideOptOuts(run);
		RK29_LintOverrides.VerifyOverrideTargets(run);
		RK29_LintRosters.VerifyKitLines(run);
		RK29_LintRosters.VerifySpecialties(run);
		RK29_LintRosters.VerifyDefaultKits(run);
		RK29_LintOverrides.VerifyTargetsReached(run);
		RK29_LintContents.VerifyContents(run);
		RK29_LintLists.VerifyDuplicateEntries(run);
		RK29_LintLists.VerifyNoneEntries(run);
		RK29_LintLists.VerifyStarts(run);
		RK29_LintLists.VerifySorting(run);
		RK29_LintLists.VerifyBudgets(run);
		RK29_LintLists.VerifyFactionKeys(run);
		RK29_LintAmmo.VerifyAmmo(run);
		RK29_LintNames.VerifyVersions(run);
		RK29_LintOverrides.VerifyExclusions(run);
		RK29_LintClothes.VerifyGarmentAttachments(run);
		RK29_LintClothes.VerifyGarmentRows(run);
		RK29_LintNames.VerifyWireIds(run);
		RK29_LintGearSets.VerifyGearSets(run);
		RK29_LintNames.VerifyTags(run);
		RK29_LintAttachments.VerifyFitRules(run, reach);
		RK29_LintClothes.VerifyGearRules(run);
	}
}
