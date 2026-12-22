//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseContainerCustomTitleFields({"m_sFactionKey", "m_sRole", "m_sGun"}, "%1 %2 %3")]
class RK29_TagExcept
{
	[Attribute(desc: "Side that has the gear anyway, e.g. RHS_AFRF. EMPTY = every side", category: "29th")]
	string m_sFactionKey;

	[Attribute(desc: "Role that has the gear anyway, an m_sRole, e.g. sniper. EMPTY = every role", category: "29th")]
	string m_sRole;

	[Attribute(desc: "Gun that has the gear anyway, a weapon id, e.g. sr3m: the gun itself, its ammunition and what fits on it. A gun with versions reaches all of them. A gun type, e.g. pump_shotgun, or a tag holding gun types, e.g. shotgun, reaches every gun of that kind. EMPTY = everything the side and role hold", category: "29th")]
	string m_sGun;

	//------------------------------------------------------------------------------------------------
	bool Reaches(string factionKey, string role)
	{
		return (m_sFactionKey == "" || m_sFactionKey == factionKey) && (m_sRole == "" || m_sRole == role);
	}

	//------------------------------------------------------------------------------------------------
	string Describe()
	{
		array<string> parts = {};
		if (m_sFactionKey != "")
			parts.Insert(m_sFactionKey);
		if (m_sRole != "")
			parts.Insert(m_sRole);
		if (m_sGun != "")
			parts.Insert(m_sGun);
		return SCR_StringHelper.Join(" ", parts);
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_TagDef
{
	[Attribute(desc: "The tag's name, lower case, e.g. heavy_anti_tank. A gun type or an item type in lower case is a tag already, and gets a line here only to contain other tags, to sit inside one, or to start off", category: "29th")]
	string m_sId;

	[Attribute(desc: "Tags inside this one: taking it away or giving it back reaches them too, and everything inside them. anti_tank contains light_anti_tank and heavy_anti_tank. A tag sits inside one tag only", category: "29th")]
	ref array<ref RK29_TagDef> m_aContains;

	[Attribute(desc: "Tags written elsewhere in the catalog that switching this one reaches as well, for a tag that belongs in two groups. Names, not lines", category: "29th")]
	ref array<string> m_aAlsoReaches;

	[Attribute("0", desc: "Gear with this tag is in no kit until a script gives the tag back. For gear that is ready but not handed out", category: "29th")]
	bool m_bOffAtStart;

	[Attribute(desc: "Who has the gear anyway while the tag is off at start: a side, a role, a gun or kind of gun, or any of them together. A switch made in game beats these where it is aimed", category: "29th")]
	ref array<ref RK29_TagExcept> m_aExcept;

	[Attribute("0", desc: "Listed on the Loadouts page of the Game Master's 29th Menu. Unticked tags are listed there only under Show every tag, or once switched, and stay switchable by /kittag and script", category: "29th")]
	bool m_bShowInGmMenu;

	//------------------------------------------------------------------------------------------------
	void CollectInto(notnull array<ref RK29_TagDef> outDefs)
	{
		outDefs.Insert(this);
		if (!m_aContains)
			return;

		foreach (RK29_TagDef inner : m_aContains)
		{
			if (inner)
				inner.CollectInto(outDefs);
		}
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_TagCatalog
{
	[Attribute(desc: "Tags", category: "29th")]
	ref array<ref RK29_TagDef> m_aTags;
}

//------------------------------------------------------------------------------------------------
enum RK29_ETagState
{
	OFF,
	ON,
	DEFAULT,
}

//------------------------------------------------------------------------------------------------
class RK29_TagsOff
{
	protected ref array<string> m_aTags = {};
	protected ref map<string, ref array<string>> m_mExceptGuns = new map<string, ref array<string>>();

	//------------------------------------------------------------------------------------------------
	void Insert(string tag, array<string> exceptGuns = null)
	{
		if (m_aTags.Contains(tag))
			return;

		m_aTags.Insert(tag);
		if (exceptGuns && !exceptGuns.IsEmpty())
			m_mExceptGuns.Set(tag, exceptGuns);
	}

	//------------------------------------------------------------------------------------------------
	bool IsEmpty()
	{
		return m_aTags.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	bool Contains(string tag)
	{
		return m_aTags.Contains(tag);
	}

	//------------------------------------------------------------------------------------------------
	bool HasExceptGuns(string tag)
	{
		return m_mExceptGuns.Contains(tag);
	}

	//------------------------------------------------------------------------------------------------
	void CollectTags(notnull array<string> outTags)
	{
		outTags.InsertAll(m_aTags);
	}

	//------------------------------------------------------------------------------------------------
	bool Withholds(notnull RK29_KitSetup setup, notnull array<string> tags, string gun)
	{
		foreach (string tag : tags)
		{
			if (m_aTags.Contains(tag) && !IsExceptGun(setup, tag, gun))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsExceptGun(notnull RK29_KitSetup setup, string tag, string gun)
	{
		if (gun == "" || !m_mExceptGuns.Contains(tag))
			return false;

		array<string> guns = m_mExceptGuns.Get(tag);
		if (guns.Contains(gun))
			return true;

		string versionOf = RK29_KitResolve.WeaponVersionOf(setup, gun);
		if (versionOf != "" && guns.Contains(versionOf))
			return true;

		string type = RK29_KitResolve.WeaponTypeOf(setup, gun);
		return type != "" && guns.Contains(type);
	}
}

//------------------------------------------------------------------------------------------------
//! One switch: a tag on, off or as the catalog has it, for one side or all ("") and one role or
//! all ("").
class RK29_TagRule
{
	string m_sTag;
	RK29_ETagState m_eState;
	string m_sFactionKey;
	string m_sRole;

	//------------------------------------------------------------------------------------------------
	bool Reaches(string tag, string factionKey, string role)
	{
		return m_sTag == tag && (m_sFactionKey == "" || m_sFactionKey == factionKey)
			&& (m_sRole == "" || m_sRole == role);
	}

	//------------------------------------------------------------------------------------------------
	//! This rule reaches every kit `other` does, so `other` can never decide anything again.
	bool Covers(notnull RK29_TagRule other)
	{
		return Reaches(other.m_sTag, other.m_sFactionKey, other.m_sRole);
	}

	//------------------------------------------------------------------------------------------------
	bool Overlaps(notnull RK29_TagRule other)
	{
		return m_sTag == other.m_sTag
			&& (m_sFactionKey == "" || other.m_sFactionKey == "" || m_sFactionKey == other.m_sFactionKey)
			&& (m_sRole == "" || other.m_sRole == "" || m_sRole == other.m_sRole);
	}
}

//------------------------------------------------------------------------------------------------
//! Every switch made this session, oldest first: the last one that reaches a kit decides.
class RK29_TagRules
{
	static const string RULE_SEPARATOR = ";";
	static const string FIELD_SEPARATOR = ":";

	protected ref array<ref RK29_TagRule> m_aRules = {};

	//------------------------------------------------------------------------------------------------
	//! `atStart` is what the catalog says with no switch made: a switch for everybody that only
	//! says that again is dropped rather than kept.
	void Switch(string tag, RK29_ETagState state, string factionKey, string role, RK29_ETagState atStart)
	{
		RK29_TagRule rule = new RK29_TagRule();
		rule.m_sTag = tag;
		rule.m_eState = state;
		rule.m_sFactionKey = factionKey;
		rule.m_sRole = role;

		for (int i = m_aRules.Count() - 1; i >= 0; i--)
		{
			if (rule.Covers(m_aRules[i]))
				m_aRules.RemoveOrdered(i);
		}

		if (factionKey != "" || role != "" || state != atStart)
			m_aRules.Insert(rule);
		DropIdleDefaults();
	}

	//------------------------------------------------------------------------------------------------
	protected void DropIdleDefaults()
	{
		for (int i = m_aRules.Count() - 1; i >= 0; i--)
		{
			if (m_aRules[i].m_eState != RK29_ETagState.DEFAULT)
				continue;

			bool undoes = false;
			for (int j = 0; j < i; j++)
			{
				if (m_aRules[j].m_eState != RK29_ETagState.DEFAULT && m_aRules[i].Overlaps(m_aRules[j]))
					undoes = true;
			}

			if (!undoes)
				m_aRules.RemoveOrdered(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	bool IsSwitchedIn(string tag, string factionKey, string role)
	{
		RK29_TagRule there = new RK29_TagRule();
		there.m_sTag = tag;
		there.m_sFactionKey = factionKey;
		there.m_sRole = role;
		foreach (RK29_TagRule rule : m_aRules)
		{
			if (rule.m_eState != RK29_ETagState.DEFAULT && rule.Overlaps(there))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	RK29_ETagState StateFor(string tag, string factionKey, string role)
	{
		RK29_ETagState state = RK29_ETagState.DEFAULT;
		foreach (RK29_TagRule rule : m_aRules)
		{
			if (rule.Reaches(tag, factionKey, role))
				state = rule.m_eState;
		}
		return state;
	}

	//------------------------------------------------------------------------------------------------
	void CollectTags(notnull array<string> outTags)
	{
		foreach (RK29_TagRule rule : m_aRules)
		{
			if (!outTags.Contains(rule.m_sTag))
				outTags.Insert(rule.m_sTag);
		}
	}

	//------------------------------------------------------------------------------------------------
	int Count()
	{
		return m_aRules.Count();
	}

	//------------------------------------------------------------------------------------------------
	RK29_TagRule RuleAt(int i)
	{
		return m_aRules[i];
	}

	//------------------------------------------------------------------------------------------------
	bool RemoveRecord(string record)
	{
		for (int i = m_aRules.Count() - 1; i >= 0; i--)
		{
			if (RecordOf(m_aRules[i]) != record)
				continue;
			m_aRules.RemoveOrdered(i);
			DropIdleDefaults();
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static string RecordOf(notnull RK29_TagRule rule)
	{
		return rule.m_sTag + FIELD_SEPARATOR + StateText(rule.m_eState) + FIELD_SEPARATOR
			+ rule.m_sFactionKey + FIELD_SEPARATOR + rule.m_sRole;
	}

	//------------------------------------------------------------------------------------------------
	static string StateText(RK29_ETagState state)
	{
		int number = state;
		return number.ToString();
	}

	//------------------------------------------------------------------------------------------------
	static bool ReadState(string text, out RK29_ETagState state)
	{
		array<RK29_ETagState> states = {RK29_ETagState.OFF, RK29_ETagState.ON, RK29_ETagState.DEFAULT};
		foreach (RK29_ETagState known : states)
		{
			if (StateText(known) != text)
				continue;

			state = known;
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! "tag:1:US:rifleman;tag:0::" - the lint keeps ':' and ';' out of tags and roles.
	string ToWire()
	{
		string wire;
		foreach (RK29_TagRule rule : m_aRules)
		{
			if (wire != "")
				wire += RULE_SEPARATOR;
			wire += RecordOf(rule);
		}
		return wire;
	}

	//------------------------------------------------------------------------------------------------
	//! "" is "every side" and "every role". Nothing proves Split keeps TRAILING empty fields, so a
	//! short record is padded rather than dropped (RK29_QuickBar.Decode does the same).
	void FromWire(string wire)
	{
		m_aRules.Clear();
		array<string> records = {};
		wire.Split(RULE_SEPARATOR, records, true);
		foreach (string record : records)
		{
			array<string> fields = {};
			record.Split(FIELD_SEPARATOR, fields, false);
			if (fields.Count() < 2 || fields.Count() > 4 || fields[0] == "")
				continue;
			while (fields.Count() < 4)
			{
				fields.Insert("");
			}

			RK29_TagRule rule = new RK29_TagRule();
			rule.m_sTag = fields[0];
			if (!ReadState(fields[1], rule.m_eState))
				continue;
			rule.m_sFactionKey = fields[2];
			rule.m_sRole = fields[3];
			m_aRules.Insert(rule);
		}
	}
}

//------------------------------------------------------------------------------------------------
//! What tags gear has, which are off for a kit, and the server calls that switch them.
class RK29_KitTags
{
	static const string MAGNIFIED = "magnified_sight";
	static const string DONOR = "donor";

	//! A word in a switch that means every side or every role.
	static const string EVERY = "all";

	protected static const string USAGE = "/kittag add|remove|default <tag> [side|all] [role|all], /kittag reset, /kittag list, /kittag tags";
	protected static const string NOT_SWITCHED_HERE = "tags are switched on the server of a Game Master game mode";
	protected static const string NO_RIGHTS = "Switching kit tags needs an admin or a Game Master";

	//============================================================================================
	// Switching - server
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	//! Gives gear with this tag back to a side ("" = every side) and a role ("" = every role).
	//! Answers "" when done, else why not.
	static string Add_S(string tag, string factionKey = "", string role = "")
	{
		return Switch_S(tag, RK29_ETagState.ON, factionKey, role);
	}

	//------------------------------------------------------------------------------------------------
	//! Takes gear with this tag away from a side ("" = every side) and a role ("" = every role),
	//! the catalog's exceptions among them. Answers "" when done, else why not.
	static string Remove_S(string tag, string factionKey = "", string role = "")
	{
		return Switch_S(tag, RK29_ETagState.OFF, factionKey, role);
	}

	//------------------------------------------------------------------------------------------------
	static string Default_S(string tag, string factionKey = "", string role = "")
	{
		return Switch_S(tag, RK29_ETagState.DEFAULT, factionKey, role);
	}

	//------------------------------------------------------------------------------------------------
	//! Every switch undone: the tags are as the catalog says. Answers "" when done, else why not.
	static string Reset_S()
	{
		SCR_GameModeEditor gm = Holder();
		if (!Replication.IsServer() || !gm)
			return NOT_SWITCHED_HERE;

		gm.RK29_SetTagWire_S("");
		Print("[RK29] kit tags: reset to the catalog", LogLevel.NORMAL);
		return "";
	}

	//------------------------------------------------------------------------------------------------
	protected static string Switch_S(string tag, RK29_ETagState state, string factionKey, string role)
	{
		SCR_GameModeEditor gm = Holder();
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!Replication.IsServer() || !gm || !mgr || !mgr.Setup())
			return NOT_SWITCHED_HERE;

		RK29_TagRules rules = new RK29_TagRules();
		rules.FromWire(gm.RK29_GetTagWire());
		string refused = SwitchIn(mgr.Setup(), rules, tag, state, factionKey, role);
		if (refused != "")
			return refused;

		gm.RK29_SetTagWire_S(rules.ToWire());
		Print(string.Format("[RK29] kit tags: %1", Describe(tag, state, factionKey, role)), LogLevel.NORMAL);
		return "";
	}

	//------------------------------------------------------------------------------------------------
	static string SwitchIn(notnull RK29_KitSetup setup, notnull RK29_TagRules rules, string tag,
		RK29_ETagState state, string factionKey, string role)
	{
		if (!IsKnown(setup, tag))
			return "there is no tag called '" + tag + "'";
		if (factionKey != "" && !IsSide(setup, factionKey))
			return "there is no side called '" + factionKey + "'";
		if (role != "" && !IsRole(setup, role))
			return "there is no role called '" + role + "'";

		array<string> tags = {};
		Expand(setup, tag, tags);
		foreach (string t : tags)
		{
			rules.Switch(t, state, factionKey, role, StateAtStart(setup, t));
		}

		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! A chat line after "/kittag" from this player, carried out if they may switch tags. Answers
	//! what to tell them.
	static string Ask_S(int playerId, string line)
	{
		if (MaySwitch_S(playerId))
			return Command_S(line);
		return NO_RIGHTS;
	}

	//------------------------------------------------------------------------------------------------
	//! A chat line after "/kittag", from a player Ask_S has already let switch tags. Answers what
	//! to tell them.
	protected static string Command_S(string line)
	{
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!mgr || !mgr.Setup())
			return "the kit system has not started";
		RK29_KitSetup setup = mgr.Setup();

		array<string> words = {};
		line.Split(" ", words, true);
		if (words.IsEmpty())
			return USAGE;

		string verb = words[0];
		verb.ToLower();
		if (verb == "reset")
		{
			string why = Reset_S();
			if (why != "")
				return why;
			return "Every tag is as the catalog says again";
		}

		RK29_ETagState state;
		if (!ReadVerb(verb, state) || words.Count() < 2 || words.Count() > 4)
			return USAGE;

		string tag = words[1];
		tag.ToLower();

		string factionKey;
		string role;
		for (int i = 2, n = words.Count(); i < n; i++)
		{
			string asSide = words[i];
			asSide.ToUpper();
			string asRole = words[i];
			asRole.ToLower();
			if (asRole == EVERY)
				continue;
			if (factionKey == "" && IsSide(setup, asSide))
				factionKey = asSide;
			else if (role == "" && IsRole(setup, asRole))
				role = asRole;
			else
				return "'" + words[i] + "' is not a side or a role";
		}

		string refused = Switch_S(tag, state, factionKey, role);
		if (refused != "")
			return refused;
		return Describe(tag, state, factionKey, role) + ". Gear already worn stays until the kit is issued again";
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ReadVerb(string verb, out RK29_ETagState state)
	{
		if (verb == "add")
			state = RK29_ETagState.ON;
		else if (verb == "remove")
			state = RK29_ETagState.OFF;
		else if (verb == "default")
			state = RK29_ETagState.DEFAULT;
		else
			return false;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Admins and anyone holding a full Game Master editor. Anyone at all in Workbench, where the
	//! test session's player is often neither.
	protected static bool MaySwitch_S(int playerId)
	{
		bool anyone = false;
#ifdef WORKBENCH
		anyone = true;
#endif
		if (anyone || SCR_Global.IsAdmin(playerId))
			return true;

		SCR_EditorManagerCore core = SCR_EditorManagerCore.Cast(
			SCR_EditorManagerCore.GetInstance(SCR_EditorManagerCore));
		if (!core)
			return false;
		SCR_EditorManagerEntity editor = core.GetEditorManager(playerId);
		return editor && !editor.IsLimited();
	}

	//============================================================================================
	// Reading - every machine
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	//! The chat lines answered where they are typed, since the switches reach every machine: help,
	//! what is switched, and every tag, side and role. "" for a line the server has to answer.
	static string LocalAnswer(string line)
	{
		array<string> words = {};
		line.Split(" ", words, true);
		string verb;
		if (!words.IsEmpty())
		{
			verb = words[0];
			verb.ToLower();
		}

		RK29_ETagState state;
		bool known = ReadVerb(verb, state) || verb == "reset" || verb == "list" || verb == "tags";
		if (!known)
			return USAGE;

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!mgr || !mgr.Setup())
			return "";
		RK29_KitSetup setup = mgr.Setup();

		if (verb == "list")
			return SwitchedList(setup);
		if (verb == "tags")
			return NameList(setup);
		return "";
	}

	//------------------------------------------------------------------------------------------------
	static void ShowChatLine(string text)
	{
		SCR_ChatPanelManager chat = SCR_ChatPanelManager.GetInstance();
		if (chat)
			chat.ShowHelpMessage(text);
	}

	//------------------------------------------------------------------------------------------------
	//! Every offer any machine cached was built under the old switches.
	static void OnChanged()
	{
		RK29_KitResolve.ForgetOffers();

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (mgr)
			mgr.OnTagsChanged();

		GM29_ModSettingsRegistry.RequestRefresh(RK29_TagSettingsPage.PAGE_ID);
	}

	//------------------------------------------------------------------------------------------------
	protected static string SwitchedList(notnull RK29_KitSetup setup)
	{
		array<string> lines = {};
		foreach (string tag : setup.OffAtStartTags())
		{
			lines.Insert(tag + " is off at start" + ExceptText(setup.TagExceptsOf(tag)));
		}

		RK29_TagRules rules = Rules();
		if (rules)
		{
			for (int i = 0, n = rules.Count(); i < n; i++)
			{
				RK29_TagRule rule = rules.RuleAt(i);
				lines.Insert(Describe(rule.m_sTag, rule.m_eState, rule.m_sFactionKey, rule.m_sRole));
			}
		}

		if (lines.IsEmpty())
			return "No tag is switched: every kit has all its gear";
		return SCR_StringHelper.Join("\n", lines);
	}

	//------------------------------------------------------------------------------------------------
	protected static string ExceptText(array<RK29_TagExcept> excepts)
	{
		if (!excepts || excepts.IsEmpty())
			return "";

		array<string> who = {};
		foreach (RK29_TagExcept except : excepts)
		{
			who.Insert(except.Describe());
		}
		return ", except for " + SCR_StringHelper.Join(", ", who);
	}

	//------------------------------------------------------------------------------------------------
	protected static string NameList(notnull RK29_KitSetup setup)
	{
		array<string> tags = {};
		AllTags(setup, tags);

		array<string> sides = {};
		array<string> roles = {};
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (!cls)
				continue;
			if (cls.m_sSideFactionKey != "" && !sides.Contains(cls.m_sSideFactionKey))
				sides.Insert(cls.m_sSideFactionKey);
			string role = RoleOf(cls);
			if (role != "" && !roles.Contains(role))
				roles.Insert(role);
		}

		return "Tags: " + SCR_StringHelper.Join(", ", tags) + "\nSides: " + SCR_StringHelper.Join(", ", sides)
			+ "\nRoles: " + SCR_StringHelper.Join(", ", roles);
	}

	//------------------------------------------------------------------------------------------------
	static string Describe(string tag, RK29_ETagState state, string factionKey, string role)
	{
		string who = "every side";
		if (factionKey != "")
			who = factionKey;
		if (role != "")
			who += ", " + role;
		else
			who += ", every role";

		if (state == RK29_ETagState.ON)
			return string.Format("%1 given back to %2", tag, who);
		if (state == RK29_ETagState.DEFAULT)
			return string.Format("%1 back to default for %2", tag, who);
		return string.Format("%1 taken away from %2", tag, who);
	}

	//------------------------------------------------------------------------------------------------
	//! The tags off for this side and role now, the catalog's off-at-start ones included.
	static void CollectOff(notnull RK29_KitSetup setup, string factionKey, string role,
		notnull RK29_TagsOff outOff)
	{
		CollectOffIn(setup, Rules(), factionKey, role, outOff);
	}

	//------------------------------------------------------------------------------------------------
	static void CollectOffIn(notnull RK29_KitSetup setup, RK29_TagRules rules, string factionKey, string role,
		notnull RK29_TagsOff outOff)
	{
		array<string> offAtStart = setup.OffAtStartTags();
		foreach (string startOff : offAtStart)
		{
			if (rules && rules.StateFor(startOff, factionKey, role) != RK29_ETagState.DEFAULT)
				continue;

			array<string> guns = {};
			if (!IsExcepted(setup, startOff, factionKey, role, guns))
				outOff.Insert(startOff, guns);
		}

		if (!rules)
			return;

		array<string> switched = {};
		rules.CollectTags(switched);
		foreach (string tag : switched)
		{
			if (rules.StateFor(tag, factionKey, role) == RK29_ETagState.OFF)
				outOff.Insert(tag);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsExcepted(notnull RK29_KitSetup setup, string tag, string factionKey, string role,
		notnull array<string> outGuns)
	{
		array<RK29_TagExcept> excepts = setup.TagExceptsOf(tag);
		if (!excepts)
			return false;

		foreach (RK29_TagExcept except : excepts)
		{
			if (!except.Reaches(factionKey, role))
				continue;
			if (except.m_sGun == "")
				return true;
			Expand(setup, except.m_sGun, outGuns);
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static RK29_TagRules Rules()
	{
		SCR_GameModeEditor gm = Holder();
		if (!gm)
			return null;
		return gm.RK29_GetTagRules();
	}

	//------------------------------------------------------------------------------------------------
	//! The game mode that holds the switches, null outside a Game Master game mode.
	protected static SCR_GameModeEditor Holder()
	{
		return SCR_GameModeEditor.Cast(GetGame().GetGameMode());
	}

	//------------------------------------------------------------------------------------------------
	static RK29_ETagState StateAtStart(notnull RK29_KitSetup setup, string tag)
	{
		array<string> offAtStart = setup.OffAtStartTags();
		if (!offAtStart.Contains(tag))
			return RK29_ETagState.ON;
		if (setup.TagExceptsOf(tag))
			return RK29_ETagState.DEFAULT;
		return RK29_ETagState.OFF;
	}

	//------------------------------------------------------------------------------------------------
	//! The tag, every tag inside it and every tag it also reaches, each once.
	static void Expand(notnull RK29_KitSetup setup, string tag, notnull array<string> outTags)
	{
		if (tag == "" || outTags.Contains(tag))
			return;

		outTags.Insert(tag);
		RK29_TagDef def = setup.FindTagDef(tag);
		if (!def)
			return;

		if (def.m_aContains)
		{
			foreach (RK29_TagDef inner : def.m_aContains)
			{
				if (inner)
					Expand(setup, inner.m_sId, outTags);
			}
		}

		if (def.m_aAlsoReaches)
		{
			foreach (string other : def.m_aAlsoReaches)
			{
				Expand(setup, other, outTags);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool IsKnown(notnull RK29_KitSetup setup, string tag)
	{
		return setup.FindTagDef(tag) != null || IsBuiltIn(setup, tag);
	}

	//------------------------------------------------------------------------------------------------
	//! A tag gear has without anyone writing it: a gun type, an item type, magnified_sight, donor.
	static bool IsBuiltIn(notnull RK29_KitSetup setup, string tag)
	{
		if (tag == "")
			return false;
		array<string> builtIns = {};
		CollectBuiltIns(setup, builtIns);
		return builtIns.Contains(tag);
	}

	//------------------------------------------------------------------------------------------------
	//! Every name a switch takes, catalog first.
	protected static void AllTags(notnull RK29_KitSetup setup, notnull array<string> outTags)
	{
		foreach (RK29_TagDef def : setup.m_aTagDefs)
		{
			if (def && def.m_sId != "" && !outTags.Contains(def.m_sId))
				outTags.Insert(def.m_sId);
		}

		CollectBuiltIns(setup, outTags);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectBuiltIns(notnull RK29_KitSetup setup, notnull array<string> outTags)
	{
		array<int> values = {};
		SCR_Enum.GetEnumValues(RK29_EGunType, values);
		foreach (int value : values)
		{
			if (value == RK29_EGunType.NONE)
				continue;
			string typeTag = RK29_KitResolve.GunTypeId(value);
			if (!outTags.Contains(typeTag))
				outTags.Insert(typeTag);
		}

		foreach (RK29_ItemType type : setup.m_aItemTypes)
		{
			if (type && type.m_sId != "" && !outTags.Contains(type.m_sId))
				outTags.Insert(type.m_sId);
		}

		outTags.Insert(MAGNIFIED);
		outTags.Insert(DONOR);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsSide(notnull RK29_KitSetup setup, string factionKey)
	{
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (cls && cls.m_sSideFactionKey == factionKey)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsRole(notnull RK29_KitSetup setup, string role)
	{
		foreach (RK29_ClassSetup cls : setup.m_aClasses)
		{
			if (cls && RoleOf(cls) == role)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static string RoleOf(notnull RK29_ClassSetup cls)
	{
		if (cls.m_sComposition == ResourceName.Empty)
			return "";
		RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);
		if (!comp)
			return "";
		return comp.m_sRole;
	}

	//------------------------------------------------------------------------------------------------
	//! Every tag a row has in list `g`: its own, its payload's, and what the payload says it is.
	//! `ownerWeapon` is the gun whose list this is, "" for a kit's own list.
	static void TagsOf(notnull RK29_KitSetup setup, RK29_ResolvedGroup g,
		notnull RK29_ChoiceEntryBase e, notnull array<string> outTags)
	{
		AddAll(e.m_aTags, outTags);
		if (e.m_bDonorOnly)
			outTags.Insert(DONOR);

		RK29_EntryWeapon weapon = RK29_EntryWeapon.Cast(e);
		if (weapon)
		{
			RK29_WeaponDef def = setup.FindWeaponDef(weapon.m_sWeapon);
			if (!def)
				return;
			if (def.m_eType != RK29_EGunType.NONE)
				outTags.Insert(RK29_KitResolve.GunTypeId(def.m_eType));
			AddAll(def.m_aTags, outTags);
			return;
		}

		RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e);
		if (att)
		{
			RK29_AttachmentDef adef = setup.FindAttachmentDef(att.m_sAttachment);
			if (adef)
				AttachmentTagsOf(adef, g, outTags);
			return;
		}

		RK29_EntryGarment garment = RK29_EntryGarment.Cast(e);
		if (garment)
		{
			RK29_GarmentDef gdef = setup.FindGarmentDef(garment.m_sGarment);
			if (gdef)
				AddAll(gdef.m_aTags, outTags);
			return;
		}

		RK29_EntryItem item = RK29_EntryItem.Cast(e);
		if (item)
			ItemTagsOf(setup, item, outTags);
	}

	//------------------------------------------------------------------------------------------------
	static void AttachmentTagsOf(notnull RK29_AttachmentDef def, RK29_ResolvedGroup g,
		notnull array<string> outTags)
	{
		AddAll(def.m_aTags, outTags);
		if (def.m_bMagnified && (!g || !g.m_bMagnifiedExempt))
			outTags.Insert(MAGNIFIED);
	}

	//------------------------------------------------------------------------------------------------
	//! The type by the precedence RK29_KitCompose.EmitCarriedRow packs by: the row's own beside a
	//! prefab, else the item's.
	protected static void ItemTagsOf(notnull RK29_KitSetup setup, notnull RK29_EntryItem item,
		notnull array<string> outTags)
	{
		string typeId = item.m_sType;
		RK29_ItemAlias alias = setup.FindAlias(item.m_sAlias);
		if (alias)
		{
			AddAll(alias.m_aTags, outTags);
			if (item.m_sPrefab == ResourceName.Empty)
				typeId = alias.m_sType;
		}

		if (typeId != "" && !outTags.Contains(typeId))
			outTags.Insert(typeId);
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddAll(array<string> tags, notnull array<string> outTags)
	{
		if (!tags)
			return;
		foreach (string tag : tags)
		{
			if (tag != "" && !outTags.Contains(tag))
				outTags.Insert(tag);
		}
	}
}
