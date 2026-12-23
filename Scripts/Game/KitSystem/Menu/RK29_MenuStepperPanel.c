//------------------------------------------------------------------------------------------------
//! Rows with a number on them: the number, plain or as a box to type in, its two steppers, and how far a
//! press or a typed count moves it.
//------------------------------------------------------------------------------------------------
class RK29_MenuStepperPanel : RK29_MenuPanel
{
	//! Typing convenience only: what is typed is held to the row's own bounds.
	protected static const int COUNT_EDIT_MAX_CHARS = 3;

	//! Grayed, not removed: it stays clickable and moves nothing.
	protected static const float STEP_DIM = 0.25;

	//------------------------------------------------------------------------------------------------
	//! Plain text on a pinned row, a box to type in on any other. The number is the total, the loaded magazine
	//! included.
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
	//! A magazine shows its ammo glyphs instead of a picture.
	protected void StampCountRowPicture(notnull Widget row, notnull RK29_ResolvedEntry e)
	{
		ResourceName itemPrefab = e.Picture();
		int ammoFlags = RK29_AmmoGlyphs.FlagsOf(itemPrefab);
		if (ammoFlags == 0)
		{
			RK29_MenuRowKit.StampItemPreview(row, itemPrefab);
			return;
		}

		RK29_MenuRowKit.StampItemPreview(row, ResourceName.Empty);
		RK29_AmmoGlyphs.Stamp(row, ammoFlags);
	}

	//------------------------------------------------------------------------------------------------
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
	//! Ten with Ctrl, five with Shift. Read from actions in RK29_KitMenuContext, this dialog's own.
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
	//! Needed because ToInt answers 0 for "abc" and "" too, and a typing mistake would empty the row.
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
