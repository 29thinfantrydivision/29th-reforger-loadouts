//------------------------------------------------------------------------------------------------
class RK29_TagScope
{
	string m_sSide;
	string m_sRole;
	ref RK29_TagsOff m_Off = new RK29_TagsOff();
}

//------------------------------------------------------------------------------------------------
class RK29_TagSettingsPage : GM29_ModSettingsPage
{
	static const string PAGE_ID = "loadouts";

	static const string KEY_SIDE = "side";
	static const string KEY_ROLE = "role";
	static const string KEY_SHOW_ALL = "show_all";
	static const string KEY_SWITCH = "switch";
	static const string UNDO_PREFIX = "undo:";
	static const string KEEP_PREFIX = "keep:";
	static const string SNAPSHOT_RULES = "rules";

	static const string PICK_NONE = "none";
	static const string TOKEN_SEPARATOR = ":";

	protected static const string LABEL_SEPARATOR = " / ";
	protected static const string RECORD_SEPARATOR = ",";
	protected static const int STATE_MIXED = -1;
	protected static const int STATE_OFF = 0;
	protected static const int STATE_ON = 1;

	protected string m_sSide = RK29_KitTags.EVERY;
	protected string m_sRole = RK29_KitTags.EVERY;
	protected string m_sAppliedChange;

	protected RK29_KitSetup m_ScopesFor;
	protected ref array<string> m_aKitSides = {};
	protected ref array<string> m_aKitRoles = {};

	//------------------------------------------------------------------------------------------------
	override string GetPageId()
	{
		return PAGE_ID;
	}

	//------------------------------------------------------------------------------------------------
	override string GetPageName()
	{
		return "Loadouts";
	}

	//------------------------------------------------------------------------------------------------
	override string GetPageHint()
	{
		return "Gear the kits offer. A change reaches a kit the next time it is issued.";
	}

	//------------------------------------------------------------------------------------------------
	override bool IsAvailable()
	{
		return Holder() != null && RK29_KitManager.CurrentSetup() != null;
	}

	//------------------------------------------------------------------------------------------------
	override bool OwnsValues()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool PreviewsChanges()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void DeclareSettings(notnull array<ref GM29_ModSetting> rows)
	{
		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		SCR_GameModeEditor gm = Holder();
		if (!setup || !gm)
			return;

		array<string> kitSides = {};
		array<string> kitRoles = {};
		TurnedOnScopes(setup, kitSides, kitRoles);
		KeepPickValid(kitSides, kitRoles);

		array<string> sideIds = { RK29_KitTags.EVERY };
		array<string> sideLabels = { "Every side" };
		foreach (string side : kitSides)
		{
			if (side == "" || sideIds.Contains(side))
				continue;
			sideIds.Insert(side);
			sideLabels.Insert(SideLabel(side));
		}

		array<string> roleIds = { RK29_KitTags.EVERY };
		array<string> roleLabels = { "Every role" };
		foreach (int i, string role : kitRoles)
		{
			if (role == "" || roleIds.Contains(role))
				continue;
			if (m_sSide != RK29_KitTags.EVERY && kitSides[i] != m_sSide)
				continue;
			roleIds.Insert(role);
			roleLabels.Insert(Pretty(role));
		}

		rows.Insert(GM29_ModSetting.OptionLocal(KEY_SIDE, "Side", m_sSide, sideIds, sideLabels));
		rows.Insert(GM29_ModSetting.OptionLocal(KEY_ROLE, "Role", m_sRole, roleIds, roleLabels));

		string held = GetShownValue(KEY_SWITCH);
		RK29_TagRules rules = ShownRules(setup, gm, held);
		array<ref RK29_TagRule> heads = {};
		array<int> lineOf = {};
		GroupRules(setup, rules, heads, lineOf);

		array<string> switched = {};
		foreach (RK29_TagRule head : heads)
		{
			if (!switched.Contains(head.m_sTag))
				switched.Insert(head.m_sTag);
		}

		bool showAll = GetShownValue(KEY_SHOW_ALL) == GM29_ModSetting.BoolValue(true);
		array<string> switchIds = { PICK_NONE };
		array<string> switchLabels = { "Switch a tag..." };
		array<ref RK29_TagScope> scopes = {};
		PickedScopes(setup, rules, kitSides, kitRoles, scopes);
		array<string> searchedOnly = {};
		DeclareSwitchOptions(setup, rules, showAll, switched, scopes, switchIds, switchLabels, searchedOnly);
		rows.Insert(GM29_ModSetting.OptionDynamic(KEY_SWITCH, "Switch", PICK_NONE, switchIds, switchLabels)
			.MarkSearchable(searchedOnly, PICK_NONE));

		array<string> live = {};
		LiveRecords(gm, live);
		DeclareSwitchedNow(setup, rules, heads, lineOf, live, rows);

		rows.Insert(GM29_ModSetting.Header("Advanced"));
		rows.Insert(GM29_ModSetting.Bool(KEY_SHOW_ALL, "Show every tag", false));
	}

	//------------------------------------------------------------------------------------------------
	protected void DeclareSwitchOptions(notnull RK29_KitSetup setup, notnull RK29_TagRules rules, bool showAll,
		notnull array<string> switched, notnull array<ref RK29_TagScope> scopes,
		notnull array<string> outIds, notnull array<string> outLabels, notnull array<string> outSearchedOnly)
	{
		array<string> contained = {};
		foreach (RK29_TagDef def : setup.m_Tags.m_aAll)
		{
			if (!def || !def.m_aContains)
				continue;
			foreach (RK29_TagDef inner : def.m_aContains)
			{
				if (inner)
					contained.Insert(inner.m_sId);
			}
		}

		foreach (RK29_TagDef root : setup.m_Tags.m_aAll)
		{
			if (root && root.m_sId != "" && !contained.Contains(root.m_sId))
				ListTag(setup, rules, root, "", "", showAll, switched, scopes, outIds, outLabels, outSearchedOnly);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A tag the page does not list is still an option, one only a search finds. Its label names every group it
	//! is in; a listed tag's names only the listed ones.
	protected void ListTag(notnull RK29_KitSetup setup, notnull RK29_TagRules rules, notnull RK29_TagDef def,
		string parentLabel, string parentPath, bool showAll,
		notnull array<string> switched, notnull array<ref RK29_TagScope> scopes,
		notnull array<string> outIds, notnull array<string> outLabels, notnull array<string> outSearchedOnly)
	{
		string path = LabelUnder(parentPath, def);
		string label = parentLabel;
		string shown = path;
		bool listed = showAll || def.m_bShowInGmMenu || switched.Contains(def.m_sId);
		if (listed)
		{
			label = LabelUnder(parentLabel, def);
			shown = label;
		}

		int before = outIds.Count();
		int state = StateOf(setup, def.m_sId, scopes);
		if (state != STATE_ON)
		{
			outIds.Insert(SwitchToken(RK29_ETagState.ON, def.m_sId));
			outLabels.Insert(shown + " - turn on");
		}
		if (state != STATE_OFF)
		{
			outIds.Insert(SwitchToken(RK29_ETagState.OFF, def.m_sId));
			outLabels.Insert(shown + " - turn off");
		}
		if (IsSwitched(setup, rules, def.m_sId, scopes))
		{
			outIds.Insert(SwitchToken(RK29_ETagState.DEFAULT, def.m_sId));
			outLabels.Insert(shown + " - back to default");
		}

		if (!listed)
		{
			for (int i = before, count = outIds.Count(); i < count; i++)
			{
				outSearchedOnly.Insert(outIds[i]);
			}
		}

		if (!def.m_aContains)
			return;

		foreach (RK29_TagDef child : def.m_aContains)
		{
			if (child)
				ListTag(setup, rules, child, label, path, showAll, switched, scopes, outIds, outLabels, outSearchedOnly);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static string LabelUnder(string parentLabel, notnull RK29_TagDef def)
	{
		if (parentLabel == "")
			return Pretty(def.m_sId);

		return parentLabel + LABEL_SEPARATOR + Pretty(def.m_sId);
	}

	//------------------------------------------------------------------------------------------------
	protected static void DeclareSwitchedNow(notnull RK29_KitSetup setup, notnull RK29_TagRules rules,
		notnull array<ref RK29_TagRule> heads, notnull array<int> lineOf, notnull array<string> live,
		notnull array<ref GM29_ModSetting> rows)
	{
		array<ref GM29_ModSetting> lines = {};
		array<string> shownRecords = {};
		array<int> shown = {};
		foreach (int line : lineOf)
		{
			if (shown.Contains(line))
				continue;

			shown.Insert(line);
			array<string> members = {};
			bool waiting = false;
			for (int i = 0, n = lineOf.Count(); i < n; i++)
			{
				if (lineOf[i] != line)
					continue;

				string record = RK29_TagRules.RecordOf(rules.RuleAt(i));
				members.Insert(record);
				shownRecords.Insert(record);
				if (!live.Contains(record))
					waiting = true;
			}

			GM29_ModSetting switchedLine = GM29_ModSetting.Removable(
				UNDO_PREFIX + SCR_StringHelper.Join(RECORD_SEPARATOR, members), LineLabel(heads[line]), KEY_SWITCH);
			if (waiting)
				switchedLine.MarkWaiting();
			lines.Insert(switchedLine);
		}

		DeclareRemovals(setup, live, shownRecords, lines);
		if (lines.IsEmpty())
		{
			rows.Insert(GM29_ModSetting.Header("Nothing switched: every tag is as it starts"));
			return;
		}

		rows.Insert(GM29_ModSetting.Header("Switched now"));
		foreach (GM29_ModSetting declared : lines)
		{
			rows.Insert(declared);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void DeclareRemovals(notnull RK29_KitSetup setup, notnull array<string> live,
		notnull array<string> shownRecords, notnull array<ref GM29_ModSetting> outLines)
	{
		array<string> gone = {};
		foreach (string record : live)
		{
			if (!shownRecords.Contains(record))
				gone.Insert(record);
		}

		if (gone.IsEmpty())
			return;

		RK29_TagRules removed = new RK29_TagRules();
		removed.FromWire(SCR_StringHelper.Join(RK29_TagRules.RULE_SEPARATOR, gone));
		array<ref RK29_TagRule> heads = {};
		array<int> lineOf = {};
		GroupRules(setup, removed, heads, lineOf);

		array<int> shown = {};
		foreach (int line : lineOf)
		{
			if (shown.Contains(line))
				continue;

			shown.Insert(line);
			array<string> members = {};
			for (int i = 0, n = lineOf.Count(); i < n; i++)
			{
				if (lineOf[i] == line)
					members.Insert(RK29_TagRules.RecordOf(removed.RuleAt(i)));
			}

			outLines.Insert(GM29_ModSetting.Removable(KEEP_PREFIX + SCR_StringHelper.Join(RECORD_SEPARATOR, members),
				LineLabel(heads[line]), KEY_SWITCH).MarkLeaving());
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void HeldOps(string held, notnull array<string> outOps)
	{
		if (held != PICK_NONE)
			held.Split(RK29_TagRules.RULE_SEPARATOR, outOps, true);
	}

	//------------------------------------------------------------------------------------------------
	protected static void LiveRecords(notnull SCR_GameModeEditor gm, notnull array<string> outRecords)
	{
		string wire = gm.RK29_GetTagWire();
		wire.Split(RK29_TagRules.RULE_SEPARATOR, outRecords, true);
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_TagRules ShownRules(notnull RK29_KitSetup setup, notnull SCR_GameModeEditor gm, string held)
	{
		RK29_TagRules rules = new RK29_TagRules();
		rules.FromWire(gm.RK29_GetTagWire());
		array<string> applied = {};
		array<string> refusals = {};
		ApplyHeld(setup, rules, held, applied, refusals);
		return rules;
	}

	//------------------------------------------------------------------------------------------------
	protected static void RecordsAfter(notnull RK29_KitSetup setup, notnull SCR_GameModeEditor gm,
		notnull array<string> ops, int count, notnull array<string> outRecords)
	{
		array<string> first = {};
		for (int i = 0; i < count; i++)
		{
			first.Insert(ops[i]);
		}

		string wire = ShownRules(setup, gm, SCR_StringHelper.Join(RK29_TagRules.RULE_SEPARATOR, first)).ToWire();
		wire.Split(RK29_TagRules.RULE_SEPARATOR, outRecords, true);
	}

	//------------------------------------------------------------------------------------------------
	protected static void DropOpsFor(notnull RK29_KitSetup setup, notnull SCR_GameModeEditor gm,
		notnull array<string> ops, notnull array<string> records, bool added)
	{
		array<int> drop = {};
		array<string> before = {};
		LiveRecords(gm, before);
		for (int i = 0, n = ops.Count(); i < n; i++)
		{
			array<string> after = {};
			RecordsAfter(setup, gm, ops, i + 1, after);
			foreach (string record : records)
			{
				bool had = before.Contains(record);
				bool has = after.Contains(record);
				if ((added && !had && has) || (!added && had && !has))
				{
					drop.Insert(i);
					break;
				}
			}

			before = after;
		}

		for (int d = drop.Count() - 1; d >= 0; d--)
		{
			ops.RemoveOrdered(drop[d]);
		}

		if (!added)
			return;

		array<string> now = {};
		RecordsAfter(setup, gm, ops, ops.Count(), now);
		array<string> still = {};
		foreach (string kept : records)
		{
			if (now.Contains(kept))
				still.Insert(kept);
		}

		if (!still.IsEmpty())
			ops.Insert(UNDO_PREFIX + SCR_StringHelper.Join(RECORD_SEPARATOR, still));
	}

	//------------------------------------------------------------------------------------------------
	protected static void ApplyHeld(notnull RK29_KitSetup setup, notnull RK29_TagRules rules, string held,
		notnull array<string> outApplied, notnull array<string> outRefusals)
	{
		array<string> ops = {};
		HeldOps(held, ops);
		foreach (string op : ops)
		{
			string undone = RecordOfAction(op);
			if (undone != "")
			{
				array<string> records = {};
				undone.Split(RECORD_SEPARATOR, records, true);
				int removed = 0;
				foreach (string record : records)
				{
					if (rules.RemoveRecord(record))
						removed++;
				}

				if (removed == 0)
					outRefusals.Insert(op + ": that switch is no longer in force");
				else
					outApplied.Insert(op);
				continue;
			}

			RK29_ETagState state;
			string tag;
			string factionKey;
			string role;
			if (!ReadSwitch(op, state, tag, factionKey, role))
			{
				outRefusals.Insert(op + ": not a switch");
				continue;
			}

			string refused = RK29_KitTags.SwitchIn(setup, rules, tag, state, factionKey, role);
			if (refused != "")
				outRefusals.Insert(op + ": " + refused);
			else
				outApplied.Insert(op);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void GroupRules(notnull RK29_KitSetup setup, notnull RK29_TagRules rules,
		notnull array<ref RK29_TagRule> outHeads, notnull array<int> outLineOf)
	{
		int count = rules.Count();
		for (int r = 0; r < count; r++)
		{
			outLineOf.Insert(-1);
		}

		array<string> groups = {};
		array<int> sizes = {};
		foreach (RK29_TagDef def : setup.m_Tags.m_aAll)
		{
			if (!def || def.m_sId == "" || !IsGroup(def))
				continue;

			array<string> reached = {};
			RK29_KitTags.Expand(setup, def.m_sId, reached);
			int at = 0;
			while (at < sizes.Count() && sizes[at] >= reached.Count())
			{
				at++;
			}
			groups.InsertAt(def.m_sId, at);
			sizes.InsertAt(reached.Count(), at);
		}

		foreach (string group : groups)
		{
			array<string> members = {};
			RK29_KitTags.Expand(setup, group, members);
			for (int i = 0; i < count; i++)
			{
				RK29_TagRule like = rules.RuleAt(i);
				if (outLineOf[i] != -1 || !members.Contains(like.m_sTag))
					continue;

				array<int> matches = {};
				if (!MatchGroup(setup, rules, outLineOf, group, members, like, matches))
					continue;

				RK29_TagRule head = new RK29_TagRule();
				head.m_sTag = group;
				head.m_eState = like.m_eState;
				head.m_sFactionKey = like.m_sFactionKey;
				head.m_sRole = like.m_sRole;
				int line = outHeads.Insert(head);
				foreach (int match : matches)
				{
					outLineOf[match] = line;
				}
			}
		}

		for (int k = 0; k < count; k++)
		{
			if (outLineOf[k] == -1)
				outLineOf[k] = outHeads.Insert(rules.RuleAt(k));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool MatchGroup(notnull RK29_KitSetup setup, notnull RK29_TagRules rules,
		notnull array<int> lineOf, string group, notnull array<string> members,
		notnull RK29_TagRule like, notnull array<int> outMatches)
	{
		bool headed = FindSame(rules, lineOf, group, like) >= 0;
		bool everywhere = like.m_sFactionKey == "" && like.m_sRole == "";
		foreach (string member : members)
		{
			int same = FindSame(rules, lineOf, member, like);
			if (same >= 0)
				outMatches.Insert(same);
			else if (like.m_eState == RK29_ETagState.DEFAULT && (headed || IsGroup(setup.m_Tags.Find(member)))
				&& !rules.IsSwitchedIn(member, like.m_sFactionKey, like.m_sRole))
				continue;
			else if (!everywhere || RK29_KitTags.StateAtStart(setup, member) != like.m_eState)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static int FindSame(notnull RK29_TagRules rules, notnull array<int> lineOf, string tag,
		notnull RK29_TagRule like)
	{
		for (int j = 0, n = rules.Count(); j < n; j++)
		{
			if (lineOf[j] != -1)
				continue;

			RK29_TagRule rule = rules.RuleAt(j);
			if (rule.m_sTag == tag && rule.m_eState == like.m_eState && rule.m_sFactionKey == like.m_sFactionKey
				&& rule.m_sRole == like.m_sRole)
				return j;
		}

		return -1;
	}

	//------------------------------------------------------------------------------------------------
	protected static string LineLabel(notnull RK29_TagRule rule)
	{
		string state = " off";
		if (rule.m_eState == RK29_ETagState.ON)
			state = " on";
		else if (rule.m_eState == RK29_ETagState.DEFAULT)
			state = " default";

		string side = "every side";
		if (rule.m_sFactionKey != "")
			side = SideLabel(rule.m_sFactionKey);

		string role = "every role";
		if (rule.m_sRole != "")
			role = Pretty(rule.m_sRole);

		return Pretty(rule.m_sTag) + state + ": " + side + ", " + role;
	}

	//------------------------------------------------------------------------------------------------
	override string GetValue(string key)
	{
		if (key == KEY_SIDE)
			return m_sSide;
		if (key == KEY_ROLE)
			return m_sRole;
		if (key == KEY_SWITCH)
			return PICK_NONE;

		SCR_GameModeEditor gm = Holder();
		if (key == KEY_SHOW_ALL)
			return GM29_ModSetting.BoolValue(gm != null && gm.RK29_GetTagsShowAll());

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	override void SetValue(string key, string value)
	{
		if (key == KEY_SIDE || key == KEY_ROLE)
		{
			if (key == KEY_SIDE)
				m_sSide = value;
			else
				m_sRole = value;
			GM29_ModSettingsRegistry.RequestRefresh(PAGE_ID);
			return;
		}

		SCR_GameModeEditor gm = Holder();
		if (key == KEY_SHOW_ALL)
		{
			if (gm)
				gm.RK29_SetTagsShowAll_S(value == GM29_ModSetting.BoolValue(true));
			return;
		}

		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		if (key != KEY_SWITCH || !gm || !setup)
			return;

		RK29_TagRules rules = new RK29_TagRules();
		rules.FromWire(gm.RK29_GetTagWire());
		array<string> applied = {};
		array<string> refusals = {};
		ApplyHeld(setup, rules, value, applied, refusals);
		gm.RK29_SetTagWire_S(rules.ToWire());

		m_sAppliedChange = DescribeHeld(SCR_StringHelper.Join(RK29_TagRules.RULE_SEPARATOR, applied));
		if (m_sAppliedChange != "")
			Print(string.Format("[RK29] kit tags: %1", m_sAppliedChange), LogLevel.NORMAL);
		foreach (string refusal : refusals)
		{
			Print(string.Format("[RK29] kit tags: Loadouts page refused %1", refusal), LogLevel.WARNING);
		}
	}

	//------------------------------------------------------------------------------------------------
	override string HoldChange(string key, string held, string picked)
	{
		if (key != KEY_SWITCH)
			return picked;

		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		SCR_GameModeEditor gm = Holder();
		if (!setup || !gm)
			return PICK_NONE;

		array<string> ops = {};
		HeldOps(held, ops);
		if (picked.StartsWith(UNDO_PREFIX) || picked.StartsWith(KEEP_PREFIX))
		{
			bool added = picked.StartsWith(UNDO_PREFIX);
			string prefix = KEEP_PREFIX;
			if (added)
				prefix = UNDO_PREFIX;

			array<string> records = {};
			string list = picked.Substring(prefix.Length(), picked.Length() - prefix.Length());
			list.Split(RECORD_SEPARATOR, records, true);
			DropOpsFor(setup, gm, ops, records, added);
		}
		else if (picked != PICK_NONE && picked != "")
		{
			ops.Insert(picked);
		}

		if (ops.IsEmpty())
			return PICK_NONE;

		string joined = SCR_StringHelper.Join(RK29_TagRules.RULE_SEPARATOR, ops);
		if (ShownRules(setup, gm, joined).ToWire() == gm.RK29_GetTagWire())
			return PICK_NONE;
		return joined;
	}

	//------------------------------------------------------------------------------------------------
	override string DescribeChange(string key, string value)
	{
		if (key != KEY_SWITCH)
			return string.Empty;
		if (m_sAppliedChange == "")
			return "nothing changed, those switches were no longer in force";
		return m_sAppliedChange;
	}

	//------------------------------------------------------------------------------------------------
	protected static string DescribeHeld(string held)
	{
		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		array<string> ops = {};
		HeldOps(held, ops);
		array<string> lines = {};
		foreach (string op : ops)
		{
			string undone = RecordOfAction(op);
			if (undone == "")
			{
				RK29_ETagState state;
				string tag;
				string factionKey;
				string role;
				if (ReadSwitch(op, state, tag, factionKey, role))
					lines.Insert(RK29_KitTags.Describe(Pretty(tag), state, factionKey, role));
				continue;
			}

			array<string> records = {};
			undone.Split(RECORD_SEPARATOR, records, true);
			RK29_TagRules parsed = new RK29_TagRules();
			parsed.FromWire(SCR_StringHelper.Join(RK29_TagRules.RULE_SEPARATOR, records));
			array<ref RK29_TagRule> heads = {};
			array<int> lineOf = {};
			if (setup)
				GroupRules(setup, parsed, heads, lineOf);

			foreach (RK29_TagRule head : heads)
			{
				lines.Insert("undone: " + RK29_KitTags.Describe(Pretty(head.m_sTag), head.m_eState,
					head.m_sFactionKey, head.m_sRole));
			}
		}

		return SCR_StringHelper.Join(" | ", lines);
	}

	//------------------------------------------------------------------------------------------------
	override bool WriteSnapshot(notnull map<string, string> outData)
	{
		SCR_GameModeEditor gm = Holder();
		if (!gm)
			return false;

		outData.Set(SNAPSHOT_RULES, gm.RK29_GetTagWire());
		outData.Set(KEY_SHOW_ALL, GM29_ModSetting.BoolValue(gm.RK29_GetTagsShowAll()));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool ReadSnapshot(notnull map<string, string> inData)
	{
		SCR_GameModeEditor gm = Holder();
		if (!gm)
			return false;

		RK29_TagRules rules = new RK29_TagRules();
		rules.FromWire(inData.Get(SNAPSHOT_RULES));
		gm.RK29_SetTagWire_S(rules.ToWire());
		gm.RK29_SetTagsShowAll_S(inData.Get(KEY_SHOW_ALL) == GM29_ModSetting.BoolValue(true));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool ReadSnapshotMissing()
	{
		SCR_GameModeEditor gm = Holder();
		if (!gm)
			return false;

		gm.RK29_SetTagWire_S("");
		gm.RK29_SetTagsShowAll_S(false);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void PickedScopes(notnull RK29_KitSetup setup, notnull RK29_TagRules rules,
		notnull array<string> kitSides, notnull array<string> kitRoles, notnull array<ref RK29_TagScope> outScopes)
	{
		foreach (int k, string kitSide : kitSides)
		{
			if (m_sSide != RK29_KitTags.EVERY && kitSide != m_sSide)
				continue;
			if (m_sRole != RK29_KitTags.EVERY && kitRoles[k] != m_sRole)
				continue;

			RK29_TagScope scope = new RK29_TagScope();
			scope.m_sSide = kitSide;
			scope.m_sRole = kitRoles[k];
			outScopes.Insert(scope);
		}

		if (outScopes.IsEmpty())
		{
			RK29_TagScope picked = new RK29_TagScope();
			picked.m_sSide = PickedSide();
			picked.m_sRole = PickedRole();
			outScopes.Insert(picked);
		}

		foreach (RK29_TagScope each : outScopes)
		{
			RK29_KitTags.CollectOffIn(setup, rules, each.m_sSide, each.m_sRole, each.m_Off);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsSwitched(notnull RK29_KitSetup setup, notnull RK29_TagRules rules, string tag,
		notnull array<ref RK29_TagScope> scopes)
	{
		if (rules.Count() == 0)
			return false;

		array<string> reached = {};
		RK29_KitTags.Expand(setup, tag, reached);
		foreach (RK29_TagScope scope : scopes)
		{
			foreach (string t : reached)
			{
				if (rules.StateFor(t, scope.m_sSide, scope.m_sRole) != RK29_ETagState.DEFAULT)
					return true;
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static int StateOf(notnull RK29_KitSetup setup, string tag, notnull array<ref RK29_TagScope> scopes)
	{
		array<string> leaves = {};
		CollectLeaves(setup, tag, leaves);

		int on;
		int off;
		foreach (RK29_TagScope scope : scopes)
		{
			foreach (string leaf : leaves)
			{
				if (scope.m_Off.Contains(leaf))
					off++;
				else
					on++;
			}
		}

		if (on > 0 && off > 0)
			return STATE_MIXED;
		if (off > 0)
			return STATE_OFF;
		return STATE_ON;
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectLeaves(notnull RK29_KitSetup setup, string tag, notnull array<string> outLeaves)
	{
		array<string> reached = {};
		RK29_KitTags.Expand(setup, tag, reached);
		foreach (string t : reached)
		{
			RK29_TagDef def = setup.m_Tags.Find(t);
			if (!def || !IsGroup(def))
				outLeaves.Insert(t);
		}

		if (outLeaves.IsEmpty())
			outLeaves.Insert(tag);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsGroup(RK29_TagDef def)
	{
		if (!def)
			return false;
		return (def.m_aContains && !def.m_aContains.IsEmpty())
			|| (def.m_aAlsoReaches && !def.m_aAlsoReaches.IsEmpty());
	}

	//------------------------------------------------------------------------------------------------
	protected array<string> KitSides(notnull RK29_KitSetup setup)
	{
		if (m_ScopesFor != setup)
		{
			m_aKitSides.Clear();
			m_aKitRoles.Clear();
			CollectKitScopes(setup, m_aKitSides, m_aKitRoles);
			m_ScopesFor = setup;
		}

		return m_aKitSides;
	}

	//------------------------------------------------------------------------------------------------
	protected void TurnedOnScopes(notnull RK29_KitSetup setup, notnull array<string> outSides,
		notnull array<string> outRoles)
	{
		array<string> kitSides = KitSides(setup);
		foreach (int i, string side : kitSides)
		{
			if (!IsTurnedOn(side))
				continue;
			outSides.Insert(side);
			outRoles.Insert(m_aKitRoles[i]);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsTurnedOn(string factionKey)
	{
		if (factionKey == "")
			return true;

		FactionManager factions = GetGame().GetFactionManager();
		if (!factions)
			return true;

		Faction faction = factions.GetFactionByKey(factionKey);
		if (!faction)
			return false;

		SCR_Faction scrFaction = SCR_Faction.Cast(faction);
		return !scrFaction || scrFaction.IsPlayable();
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectKitScopes(notnull RK29_KitSetup setup, notnull array<string> outSides,
		notnull array<string> outRoles)
	{
		foreach (RK29_SideKit sideKit : setup.m_Kits.m_aAll)
		{
			if (!sideKit)
				continue;

			string side = sideKit.FactionKey();
			string role = sideKit.Role();
			bool known = false;
			foreach (int i, string seenSide : outSides)
			{
				if (seenSide == side && outRoles[i] == role)
				{
					known = true;
					break;
				}
			}

			if (known)
				continue;
			outSides.Insert(side);
			outRoles.Insert(role);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void KeepPickValid(notnull array<string> kitSides, notnull array<string> kitRoles)
	{
		if (m_sSide != RK29_KitTags.EVERY && !kitSides.Contains(m_sSide))
			m_sSide = RK29_KitTags.EVERY;

		if (m_sRole == RK29_KitTags.EVERY)
			return;

		foreach (int i, string role : kitRoles)
		{
			if (role == m_sRole && (m_sSide == RK29_KitTags.EVERY || kitSides[i] == m_sSide))
				return;
		}

		m_sRole = RK29_KitTags.EVERY;
	}

	//------------------------------------------------------------------------------------------------
	protected string SwitchToken(RK29_ETagState state, string tag)
	{
		return RK29_TagRules.StateText(state) + TOKEN_SEPARATOR + tag + TOKEN_SEPARATOR + m_sSide + TOKEN_SEPARATOR
			+ m_sRole;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ReadSwitch(string value, out RK29_ETagState state, out string tag,
		out string factionKey, out string role)
	{
		array<string> fields = {};
		value.Split(TOKEN_SEPARATOR, fields, false);
		if (fields.Count() != 4)
			return false;

		if (!RK29_TagRules.ReadState(fields[0], state))
			return false;

		tag = fields[1];
		if (tag == "")
			return false;

		factionKey = fields[2];
		if (factionKey == RK29_KitTags.EVERY)
			factionKey = "";

		role = fields[3];
		if (role == RK29_KitTags.EVERY)
			role = "";

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static string RecordOfAction(string actionId)
	{
		if (!actionId.StartsWith(UNDO_PREFIX))
			return string.Empty;
		return actionId.Substring(UNDO_PREFIX.Length(), actionId.Length() - UNDO_PREFIX.Length());
	}

	//------------------------------------------------------------------------------------------------
	protected string PickedSide()
	{
		if (m_sSide == RK29_KitTags.EVERY)
			return "";
		return m_sSide;
	}

	//------------------------------------------------------------------------------------------------
	protected string PickedRole()
	{
		if (m_sRole == RK29_KitTags.EVERY)
			return "";
		return m_sRole;
	}

	//------------------------------------------------------------------------------------------------
	protected static string SideLabel(string factionKey)
	{
		FactionManager factions = GetGame().GetFactionManager();
		if (!factions)
			return factionKey;

		Faction faction = factions.GetFactionByKey(factionKey);
		if (!faction)
			return factionKey;

		string name = WidgetManager.Translate(faction.GetFactionName());
		if (name == "")
			return factionKey;
		return name;
	}

	//------------------------------------------------------------------------------------------------
	protected static string Pretty(string id)
	{
		string text = id;
		text.Replace("_", " ");
		if (text.Length() < 2)
			return text;

		string first = text.Substring(0, 1);
		first.ToUpper();
		return first + text.Substring(1, text.Length() - 1);
	}

	//------------------------------------------------------------------------------------------------
	protected static SCR_GameModeEditor Holder()
	{
		return SCR_GameModeEditor.Cast(GetGame().GetGameMode());
	}
}
