//------------------------------------------------------------------------------------------------
//! Small widget helpers the kit screens share.
//------------------------------------------------------------------------------------------------
class RK29_WidgetUtil
{
	//------------------------------------------------------------------------------------------------
	//! The sibling is read first: a removed widget no longer answers for the next.
	static void ClearChildren(Widget parent)
	{
		if (!parent)
			return;

		Widget child = parent.GetChildren();
		while (child)
		{
			Widget next = child.GetSibling();
			child.RemoveFromHierarchy();
			child = next;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The icon and the SizeLayout that reserves its width: showing only one shifts the row's columns.
	static void RevealPair(Widget row, string boxName, string iconName, bool show)
	{
		if (!row)
			return;

		Widget box = row.FindAnyWidget(boxName);
		if (box)
			box.SetVisible(show);

		Widget icon = row.FindAnyWidget(iconName);
		if (icon)
			icon.SetVisible(show);
	}

	//------------------------------------------------------------------------------------------------
	static void SetText(Widget row, string widgetName, string text)
	{
		if (!row)
			return;

		TextWidget label = TextWidget.Cast(row.FindAnyWidget(widgetName));
		if (label)
			label.SetText(text);
	}

	//------------------------------------------------------------------------------------------------
	//! For the widgets a screen cannot work without: warns with the name of the missing one.
	static Widget Require(Widget parent, string name)
	{
		if (!parent)
			return null;

		Widget found = parent.FindAnyWidget(name);
		if (!found)
			Print(string.Format("[RK29] layout is missing the '%1' widget", name), LogLevel.WARNING);

		return found;
	}
}
