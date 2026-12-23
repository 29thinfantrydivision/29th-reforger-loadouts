//------------------------------------------------------------------------------------------------
class RK29_LoadRun
{
	string m_sEntry;
	int m_iLength = 1;
}

//------------------------------------------------------------------------------------------------
class RK29_LoadOrder
{
	protected static const int MAX_RUNS = 10;
	protected static const string ORDER_SUFFIX = "_order";
	protected static const string RUN_SUFFIX = "_run";
	protected static const string CUSTOM = "custom";

	//------------------------------------------------------------------------------------------------
	static string RunPickId(string groupId, int run)
	{
		return groupId + RUN_SUFFIX + (run + 1).ToString();
	}

	//------------------------------------------------------------------------------------------------
	protected static string OrderPickId(string groupId)
	{
		return groupId + ORDER_SUFFIX;
	}

	//------------------------------------------------------------------------------------------------
	static int CapacityOf(ResourceName weapon)
	{
		return RK29_MagazineFacts.MagazineCapacityOf(RK29_GunFacts.DefaultMagOf(weapon));
	}

	//------------------------------------------------------------------------------------------------
	static bool ReadRuns(notnull RK29_ResolvedGroup g, array<ref RK29_ChoicePick> picks,
		notnull array<ref RK29_LoadRun> outRuns)
	{
		outRuns.Clear();
		if (!g.m_bOffersLoadOrder || !picks)
			return false;

		RK29_ChoicePick order = PickOf(picks, OrderPickId(g.m_sId));
		if (!order || order.m_sEntry != CUSTOM)
			return false;

		for (int run = 0; run < MAX_RUNS; run++)
		{
			RK29_ChoicePick pick = PickOf(picks, RunPickId(g.m_sId, run));
			if (!pick || pick.m_iCount < 1)
				continue;

			if (!IsRunShell(g.FindEntry(pick.m_sEntry)))
				continue;

			RK29_LoadRun read = new RK29_LoadRun();
			read.m_sEntry = pick.m_sEntry;
			read.m_iLength = pick.m_iCount;
			outRuns.Insert(read);
		}

		return !outRuns.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	static bool IsRunShell(RK29_ResolvedEntry e)
	{
		return e && !e.m_bBlocked && RK29_EntryItem.Cast(e.m_Def) != null;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsLeadRun(notnull array<ref RK29_LoadRun> runs, int run)
	{
		return run >= 0 && run < runs.Count() - 1;
	}

	//------------------------------------------------------------------------------------------------
	static void WriteRuns(notnull array<ref RK29_ChoicePick> picks, string groupId,
		array<ref RK29_LoadRun> runs)
	{
		for (int i = picks.Count() - 1; i >= 0; i--)
		{
			RK29_ChoicePick pick = picks[i];
			if (pick && IsOwnPickId(groupId, pick.m_sGroup))
				picks.RemoveOrdered(i);
		}

		if (runs)
			AppendPicks(groupId, runs, picks);
	}

	//------------------------------------------------------------------------------------------------
	static void ExpandInto(notnull RK29_ResolvedGroup g, array<ref RK29_ChoicePick> picks,
		notnull array<ref RK29_ChoicePick> outFull)
	{
		if (PickOf(outFull, OrderPickId(g.m_sId)))
			return;

		array<ref RK29_LoadRun> runs = {};
		if (ReadRuns(g, picks, runs))
			AppendPicks(g.m_sId, runs, outFull);
	}

	//------------------------------------------------------------------------------------------------
	static void Plan(notnull RK29_LoadContext ctx, notnull array<ref RK29_LoadRun> runs, int capacity,
		notnull array<int> outPositions, array<int> outShort = null)
	{
		outPositions.Clear();
		if (outShort)
		{
			outShort.Clear();
			for (int row = 0, rows = ctx.m_Group.m_aEntries.Count(); row < rows; row++)
			{
				outShort.Insert(0);
			}
		}

		int asked = 0;
		int last = runs.Count() - 1;
		foreach (int run, RK29_LoadRun each : runs)
		{
			int length = each.m_iLength;
			if (run == last || length > capacity - asked)
				length = capacity - asked;

			int wanted = EntryIndexOf(ctx.m_Group, each.m_sEntry);
			for (int n = 0; n < length; n++)
			{
				asked++;

				int entry = wanted;
				if (!ctx.m_aCounts.IsIndexValid(entry) || ctx.m_aCounts[entry] <= 0)
				{
					if (outShort && outShort.IsIndexValid(wanted))
						outShort[wanted] = outShort[wanted] + 1;
					entry = ctx.FallbackEntry();
				}

				if (entry < 0)
					continue;

				ctx.m_aCounts[entry] = ctx.m_aCounts[entry] - 1;
				outPositions.Insert(entry);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static void Shortfalls(notnull RK29_ResolvedGroup g, notnull array<int> carried, int seatedEntry,
		notnull array<ref RK29_LoadRun> runs, int capacity, notnull array<int> outShort)
	{
		array<int> counts = {};
		counts.Copy(carried);

		RK29_LoadContext ctx = new RK29_LoadContext();
		ctx.m_Group = g;
		ctx.m_aCounts = counts;
		ctx.m_iSeatedEntry = seatedEntry;

		array<int> positions = {};
		Plan(ctx, runs, capacity, positions, outShort);
	}

	//------------------------------------------------------------------------------------------------
	static string ShortfallLine(string shell, int missing)
	{
		return string.Format("Not enough %1 carried - %2 short", shell, missing);
	}

	//------------------------------------------------------------------------------------------------
	static int RunMax(notnull RK29_ResolvedGroup g, notnull array<ref RK29_LoadRun> runs, int run,
		notnull array<int> carried, int capacity)
	{
		if (!runs.IsIndexValid(run))
			return 1;

		string entryId = runs[run].m_sEntry;
		int room = capacity - 1;
		int left = 0;
		int entry = EntryIndexOf(g, entryId);
		if (carried.IsIndexValid(entry))
			left = carried[entry];

		int last = runs.Count() - 1;
		foreach (int other, RK29_LoadRun each : runs)
		{
			if (other == run || other == last)
				continue;

			room -= each.m_iLength;
			if (each.m_sEntry == entryId)
				left -= each.m_iLength;
		}

		return Math.MaxInt(1, Math.MinInt(room, left));
	}

	//------------------------------------------------------------------------------------------------
	static int RestLength(notnull array<ref RK29_LoadRun> runs, int capacity)
	{
		return Math.MaxInt(0, capacity - LeadLength(runs));
	}

	//------------------------------------------------------------------------------------------------
	static bool CanAddRun(notnull array<ref RK29_LoadRun> runs, int capacity)
	{
		return runs.Count() < MAX_RUNS && LeadLength(runs) + 2 <= capacity;
	}

	//------------------------------------------------------------------------------------------------
	static void AddRun(notnull RK29_ResolvedGroup g, notnull array<ref RK29_LoadRun> runs)
	{
		if (runs.IsEmpty())
			return;

		int above = runs.Count() - 1;
		if (above > 0)
			above--;

		RK29_LoadRun added = new RK29_LoadRun();
		added.m_sEntry = NextShellAfter(g, runs[above].m_sEntry, runs[runs.Count() - 1].m_sEntry);
		runs.InsertAt(added, runs.Count() - 1);
	}

	//------------------------------------------------------------------------------------------------
	protected static string NextShellAfter(notnull RK29_ResolvedGroup g, string entryId, string avoid)
	{
		array<string> shells = {};
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (IsRunShell(e))
				shells.Insert(e.m_sId);
		}

		if (shells.IsEmpty())
			return entryId;

		int at = shells.Find(entryId);
		for (int step = 1; step < shells.Count(); step++)
		{
			string candidate = shells[(at + step) % shells.Count()];
			if (candidate != avoid)
				return candidate;
		}

		if (at >= 0 && entryId != avoid)
			return entryId;

		return shells[(at + 1) % shells.Count()];
	}

	//------------------------------------------------------------------------------------------------
	protected static int LeadLength(notnull array<ref RK29_LoadRun> runs)
	{
		int length = 0;
		int last = runs.Count() - 1;
		foreach (int run, RK29_LoadRun each : runs)
		{
			if (run != last)
				length += each.m_iLength;
		}
		return length;
	}

	//------------------------------------------------------------------------------------------------
	protected static void AppendPicks(string groupId, notnull array<ref RK29_LoadRun> runs,
		notnull array<ref RK29_ChoicePick> outPicks)
	{
		if (runs.IsEmpty())
			return;

		outPicks.Insert(NewPick(OrderPickId(groupId), CUSTOM, 1));

		int last = runs.Count() - 1;
		foreach (int run, RK29_LoadRun each : runs)
		{
			int length = each.m_iLength;
			if (run == last)
				length = 1;
			outPicks.Insert(NewPick(RunPickId(groupId, run), each.m_sEntry, length));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsOwnPickId(string groupId, string pickGroup)
	{
		if (pickGroup == OrderPickId(groupId))
			return true;

		for (int run = 0; run < MAX_RUNS; run++)
		{
			if (pickGroup == RunPickId(groupId, run))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static int EntryIndexOf(notnull RK29_ResolvedGroup g, string entryId)
	{
		foreach (int i, RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e && e.m_sId == entryId)
				return i;
		}
		return -1;
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_ChoicePick PickOf(notnull array<ref RK29_ChoicePick> picks, string groupId)
	{
		foreach (RK29_ChoicePick pick : picks)
		{
			if (pick && pick.m_sGroup == groupId)
				return pick;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_ChoicePick NewPick(string groupId, string entryId, int count)
	{
		RK29_ChoicePick pick = new RK29_ChoicePick();
		pick.m_sGroup = groupId;
		pick.m_sEntry = entryId;
		pick.m_iCount = count;
		return pick;
	}
}
