//------------------------------------------------------------------------------------------------
//! Reads and writes a JSON file in the profile. A write goes to "<path>.new" and replaces the file only once
//! it reads back, so an interrupted save does not lose the old one.
class RK29_ProfileFile
{
	protected static const string PENDING_SUFFIX = ".new";

	//------------------------------------------------------------------------------------------------
	static bool Exists(notnull JsonApiStruct shape, string path)
	{
		return FileIO.FileExists(Source(shape, path));
	}

	//------------------------------------------------------------------------------------------------
	static bool Read(notnull JsonApiStruct data, string path)
	{
		string source = Source(data, path);
		return Complete(ReadText(source)) && data.LoadFromFile(source);
	}

	//------------------------------------------------------------------------------------------------
	static bool Write(notnull JsonApiStruct data, string path)
	{
		string pending = path + PENDING_SUFFIX;
		if (Source(data, path) == pending)
			return false;

		// PackToFile, not SaveToFile, which only writes data an earlier load left on the struct
		if (!data.PackToFile(pending) || !Loads(data, pending))
		{
			FileIO.DeleteFile(pending);
			return false;
		}

		return Promote(pending, path);
	}

	//------------------------------------------------------------------------------------------------
	protected static string Source(notnull JsonApiStruct shape, string path)
	{
		string pending = path + PENDING_SUFFIX;
		if (!FileIO.FileExists(pending))
			return path;

		if (!Loads(shape, pending))
		{
			Print("[RK29] " + pending + " was cut short and is discarded - " + path
				+ " is kept as it was", LogLevel.WARNING);
			FileIO.DeleteFile(pending);
			return path;
		}

		if (Loads(shape, path))
		{
			Print("[RK29] " + pending + " is left from an interrupted save and is discarded - "
				+ path + " reads and is kept", LogLevel.WARNING);
			FileIO.DeleteFile(pending);
			return path;
		}

		if (!Promote(pending, path))
		{
			Print("[RK29] " + path + " could not be restored from " + pending + " - reading "
				+ pending + " and refusing writes until it can", LogLevel.WARNING);
			return pending;
		}

		Print("[RK29] " + path + " restored from " + pending + " after an interrupted save",
			LogLevel.WARNING);
		return path;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool Promote(string pending, string path)
	{
		string text = ReadText(pending);
		FileIO.DeleteFile(path);
		if (!FileIO.CopyFile(pending, path) || ReadText(path) != text)
			return false;

		FileIO.DeleteFile(pending);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool Loads(notnull JsonApiStruct shape, string path)
	{
		if (!Complete(ReadText(path)))
			return false;

		JsonApiStruct check = JsonApiStruct.Cast(shape.Type().Spawn());
		return check && check.LoadFromFile(path);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool Complete(string text)
	{
		int depth;
		bool inString;
		bool escaped;
		bool closed;
		for (int i = 0, count = text.Length(); i < count; i++)
		{
			int c = text.ToAscii(i);
			if (inString)
			{
				if (escaped)
					escaped = false;
				else if (c == 92)
					escaped = true;
				else if (c == 34)
					inString = false;

				continue;
			}

			if (c <= 32)
				continue;

			if (closed)
				return false;

			if (c == 34)
			{
				inString = true;
			}
			else if (c == 123 || c == 91)
			{
				depth++;
			}
			else if (c == 125 || c == 93)
			{
				depth--;
				if (depth < 0)
					return false;

				closed = depth == 0;
			}
			else if (depth == 0)
			{
				return false;
			}
		}

		return closed;
	}

	//------------------------------------------------------------------------------------------------
	protected static string ReadText(string path)
	{
		FileHandle file = FileIO.OpenFile(path, FileMode.READ);
		if (!file)
			return string.Empty;

		string text;
		file.Read(text, file.GetLength());
		file.Close();
		return text;
	}
}
