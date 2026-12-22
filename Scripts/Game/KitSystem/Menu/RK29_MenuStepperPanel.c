//------------------------------------------------------------------------------------------------
//! Rows with a number on them: the number, plain or as a box to type in, its two steppers, and how far a
//! press or a typed count moves it.
//------------------------------------------------------------------------------------------------
class RK29_MenuStepperPanel : RK29_MenuPanel
{
	//! Typing convenience only: what is typed is held to the row's own bounds.
	protected static const int COUNT_EDIT_MAX_CHARS = 3;

	//! Greyed, not removed: it stays clickable and moves nothing.
	protected static const float STEP_DIM = 0.25;

	//------------------------------------------------------------------------------------------------
	//! The number column of one count row, in whichever of its two forms this row can use: a plain
	//! RichText, all a pinned row can be given, or the edit box, which is the count display on a
	//! changeable row. Exactly one is ever visible. What the number means in either form is the
	//! stored total, the seated magazine included - moving the LOADED mark changes nothing the kit
	//! carries, and a LOADED row reading 0 means the gun starts empty.
	protected void StampCountCell(notnull Widget row, int current, bool pinned,
		RK29_MenuRowRef stamped)
	{
		TextWidget count = TextWidget.Cast(row.FindAnyWidget("RowCount"));
		EditBoxWidget edit = EditBoxWidget.Cast(row.FindAnyWidget("RowCountEdit"));

		if (pinned)
		{
			if (count)
			{
				count.SetVisible(true);
				count.SetText(current.ToString());
			}

			if (edit)
				edit.SetVisible(false);

			return;
		}

		if (count)
			count.SetVisible(false);

		if (!edit)
			return;

		edit.SetVisible(true);

		RK29_MenuEditHandler.Write(edit, current.ToString());

		AttachEdit(edit, COUNT_EDIT_MAX_CHARS, stamped);
	}

	//------------------------------------------------------------------------------------------------
	//! One resolution, then one of two ways of picturing it: a magazine is marked with the ammo
	//! glyphs it carries, everything else gets the item's own render. Never both - the glyphs already
	//! say it.
	protected void StampCountRowPicture(notnull Widget row, notnull RK29_ResolvedEntry e)
	{
		ResourceName itemPrefab = e.Picture();
		int ammoFlags = RK29_AmmoGlyphs.FlagsOf(itemPrefab);
		if (ammoFlags == 0)
		{
			RK29_MenuRowKit.StampItemPreview(row, itemPrefab);
			return;
		}

		// the empty prefab hides the render's column whole rather than leaving 40px open for nothing
		RK29_MenuRowKit.StampItemPreview(row, ResourceName.Empty);
		RK29_AmmoGlyphs.Stamp(row, ammoFlags);
	}

	//------------------------------------------------------------------------------------------------
	//! Affordance only: the button keeps its handler either way and the clamp in OnCountStep no-ops.
	//! Greyed means "you are standing on a bound"; which bound is named by that button's own hover
	//! tip. BtnMinus and BtnPlus are authored on RK29_CountRow.layout and RK29_RunRow.layout only.
	protected static void DimStepper(notnull Widget row, string buttonName, bool enabled)
	{
		Widget button = row.FindAnyWidget(buttonName);
		if (!button)
			return;

		if (enabled)
			button.SetOpacity(RK29_MenuRowKit.STEP_LIT);
		else
			button.SetOpacity(STEP_DIM);
	}

	//------------------------------------------------------------------------------------------------
	//! Where a press on a stepper lands: a stride past a bound stops at it, and a count already over the top
	//! still steps down.
	protected static int Stepped(int current, int step, int low, int high)
	{
		int next = current + step * StepMultiplier();
		if (step < 0)
			return Math.MaxInt(low, next);

		if (current >= high)
			return current;
		return Math.MinInt(high, next);
	}

	//------------------------------------------------------------------------------------------------
	//! How far one stepper click travels: ten with Ctrl held, five with Shift, else one. Read off the
	//! two held-key actions the mod's input config puts in DialogContext - the context the dialog
	//! host re-activates every frame, so a plain key-state read is never needed. Ctrl wins when both
	//! are held.
	protected static int StepMultiplier()
	{
		InputManager im = GetGame().GetInputManager();
		if (!im)
			return 1;
		if (im.GetActionValue("RK29_StepTen") > 0)
			return 10;
		if (im.GetActionValue("RK29_StepFive") > 0)
			return 5;
		return 1;
	}

	//------------------------------------------------------------------------------------------------
	//! What was typed, held to the bounds. Anything but digits, or no change, puts the box back.
	protected static int TypedCount(notnull EditBoxWidget edit, int current, int low, int high)
	{
		string typed = edit.GetText();
		typed = typed.Trim();

		int next = current;
		if (IsWholeNumber(typed))
			next = Math.ClampInt(typed.ToInt(), low, high);

		if (next == current)
			RK29_MenuEditHandler.Write(edit, current.ToString());
		return next;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a string is a plain run of digits. string.ToInt() cannot be asked this on its own: it
	//! reads "abc", "" and "0" as the same zero, so a mistyped row would silently empty itself. A
	//! leading sign is not accepted either - there is no negative count to express.
	protected static bool IsWholeNumber(string text)
	{
		int length = text.Length();
		if (length < 1)
			return false;

		for (int i = 0; i < length; i++)
		{
			if (!text.IsDigitAt(i))
				return false;
		}

		return true;
	}
}
