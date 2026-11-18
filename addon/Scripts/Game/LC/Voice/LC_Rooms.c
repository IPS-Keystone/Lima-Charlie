//------------------------------------------------------------------------------------------------
//! Where one person is in the engine's own room model. A building with interior audio carries a
//! WorldSubsceneComponent, in which area 0 is the outside world and areas above it are that building's
//! rooms, separated by doorways and windows the engine calls portals.
class LC_RoomLocation
{
	//! The building whose room model this location is expressed in, or null when not inside one
	IEntity m_Building;
	WorldSubsceneComponent m_Subscene;
	int m_iArea = LC_Rooms.AREA_NONE;
	//! Approximate volume of that room in cubic metres; 0 outdoors
	float m_fVolume;
	int m_iCheckedTick;
	vector m_vCheckedPosition;
	//! The layout of that building's type, looked up once per building rather than by prefab name every write.
	//! Null when it has none this building can use.
	LC_RoomLayout m_Layout;
	bool m_bLayoutKnown;

	//------------------------------------------------------------------------------------------------
	bool IsIndoors()
	{
		return m_Subscene && m_iArea > LC_Rooms.AREA_OUTSIDE && m_iArea != LC_Rooms.AREA_NONE;
	}

	//------------------------------------------------------------------------------------------------
	void Clear()
	{
		m_Building = null;
		m_Subscene = null;
		m_iArea = LC_Rooms.AREA_NONE;
		m_fVolume = 0;
		m_Layout = null;
		m_bLayoutKnown = false;
	}
}

//------------------------------------------------------------------------------------------------
//! One doorway or window, and the two areas it joins
class LC_RoomPortal
{
	int m_iPortal;
	int m_iAreaA = LC_Rooms.AREA_NONE;
	int m_iAreaB = LC_Rooms.AREA_NONE;
	//! Middle of the probe cell it was found in, in the building's local space
	vector m_vLocal;

	//------------------------------------------------------------------------------------------------
	bool JoinsKnownAreas()
	{
		return m_iAreaA != LC_Rooms.AREA_NONE && m_iAreaB != LC_Rooms.AREA_NONE && m_iAreaA != m_iAreaB;
	}
}

//------------------------------------------------------------------------------------------------
//! What passing through each usable portal of one building costs right now. Shared by every path searched in
//! that building, so its doors and windows are read once per recheck however many rooms paths start from.
class LC_RoomCosts
{
	//! Weak: a building that streams out leaves this empty, and the slot is reused
	WorldSubsceneComponent m_Subscene;
	LC_RoomLayout m_Layout;
	//! Per usable portal of the layout, by index
	ref array<float> m_aCost = {};
	//! Changes whenever any cost does, and is unique across buildings, so a path can tell its search is stale
	int m_iRevision;
	int m_iCheckedTick;
	int m_iUsedTick;
}

//------------------------------------------------------------------------------------------------
//! The cheapest muffle from one area of one building to every other area of it
class LC_RoomPaths
{
	//! Weak: a building that streams out leaves this empty, and the slot is reused
	WorldSubsceneComponent m_Subscene;
	LC_RoomLayout m_Layout;
	int m_iFrom = LC_Rooms.AREA_NONE;
	ref array<float> m_aDistance = {};
	//! The cost revision the distances were searched with
	int m_iRevision = -1;
	int m_iUsedTick;
}

//------------------------------------------------------------------------------------------------
//! The room layout of one building type.
//!
//! The engine says which area a point is in and how open each portal is, but not which areas a portal
//! joins or where it is. That is discovered here: the building is probed with small boxes to find each
//! portal, then each portal is asked what lies a short step to either side of it.
//!
//! A layout belongs to the model, so it is discovered once per prefab and reused by every copy of that
//! building on the map. Probing stops as soon as every portal the engine reports has been found.
//!
//! Layouts are saved to the player's profile, finished or not, so each building type is mapped once per
//! client and game version rather than once per session. A big building takes minutes of standing in it to
//! map at the rate the writer allows, and that is spread over as many sessions as it takes.
class LC_RoomLayout
{
	//! Side of one probe box. Smaller finds narrow portals more reliably and costs more probes.
	protected static const float CELL_M = 0.75;
	//! How far to either side of a portal we look to see which areas it joins
	protected static const float PROBE_M = 0.8;
	//! Probing gives up after this many cells, so a building whose portals cannot be found this way stops
	//! costing anything. Big enough for the five storey apartment block (about 71,000 cells), which at 40,000
	//! used to stop halfway along it with 87 of its 310 portals unfound.
	protected static const int MAX_CELLS = 120000;
	protected static const int MAX_CELLS_PER_AXIS = 200;

	//! One file per building type, named by its prefab's GUID
	protected static const string PARENT_DIRECTORY = "$profile:LimaCharlie";
	protected static const string DIRECTORY = "$profile:LimaCharlie/rooms";
	protected static const string FILE_HEADER = "LC rooms";
	//! Bump whenever probing changes what a layout would contain, so files from before are mapped again
	protected static const int FILE_FORMAT = 1;
	//! A layout being mapped is saved this often as well as when it is finished, so standing in a building for
	//! a while is not wasted if the session ends before it is done
	protected static const int SAVE_EVERY_CELLS = 4000;

	string m_sPrefab;
	int m_iAreaCount;
	int m_iPortalCount;
	ref array<ref LC_RoomPortal> m_aPortals = {};
	bool m_bComplete;
	//! Portals the engine reports that probing never located. The layout still works, it just cannot see
	//! through those doorways.
	int m_iMissing;
	int m_iCellsDone;
	//! Cells done when it was last saved or loaded
	protected int m_iSavedCells;
	//! Read from a saved file this session rather than mapped from nothing
	protected bool m_bLoaded;

	protected vector m_vMins;
	protected vector m_vMaxs;
	protected int m_iCellX;
	protected int m_iCellY;
	protected int m_iCellZ;
	protected int m_iCellsX;
	protected int m_iCellsY;
	protected int m_iCellsZ;
	protected ref map<int, ref LC_RoomPortal> m_mByPortal = new map<int, ref LC_RoomPortal>();
	//! Per area, the indexes into m_aPortals of the portals touching it. Built when mapping finishes.
	ref array<ref array<int>> m_aAreaPortals = {};

	//------------------------------------------------------------------------------------------------
	void Begin(string prefab, notnull IEntity building, notnull WorldSubsceneComponent subscene)
	{
		m_sPrefab = prefab;
		m_iAreaCount = subscene.GetAreaCount();
		m_iPortalCount = subscene.GetPortalCount();

		building.GetBounds(m_vMins, m_vMaxs);
		m_iCellsX = Math.ClampInt(Math.Ceil((m_vMaxs[0] - m_vMins[0]) / CELL_M), 1, MAX_CELLS_PER_AXIS);
		m_iCellsY = Math.ClampInt(Math.Ceil((m_vMaxs[1] - m_vMins[1]) / CELL_M), 1, MAX_CELLS_PER_AXIS);
		m_iCellsZ = Math.ClampInt(Math.Ceil((m_vMaxs[2] - m_vMins[2]) / CELL_M), 1, MAX_CELLS_PER_AXIS);

		// A building with a single area has no rooms of its own, so there is nothing to map
		if (m_iPortalCount <= 0 || m_iAreaCount <= 1)
			m_bComplete = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Probes up to cellBudget cells; returns how many were spent
	int Build(notnull IEntity building, notnull WorldSubsceneComponent subscene, int cellBudget)
	{
		if (m_bComplete)
			return 0;

		vector transform[4];
		building.GetWorldTransform(transform);

		float half = CELL_M * 0.5;
		int spent;
		// The grid running out ends the mapping too. It used to only end the batch, and the next write carried
		// on probing past the top of the building until the cap stopped it.
		bool exhausted;
		while (spent < cellBudget && m_iCellsDone < MAX_CELLS)
		{
			vector cell = Vector(m_vMins[0] + (m_iCellX + 0.5) * CELL_M, m_vMins[1] + (m_iCellY + 0.5) * CELL_M, m_vMins[2] + (m_iCellZ + 0.5) * CELL_M);
			vector mins = Vector(cell[0] - half, cell[1] - half, cell[2] - half);
			vector maxs = Vector(cell[0] + half, cell[1] + half, cell[2] + half);

			int portal = subscene.FindPortalByOBB(mins, maxs, transform);
			spent++;
			m_iCellsDone++;

			if (portal >= 0 && portal < LC_Rooms.AREA_NONE && !m_mByPortal.Contains(portal))
				Record(subscene, portal, cell);

			if (!Advance())
			{
				exhausted = true;
				break;
			}
		}

		if (exhausted || m_aPortals.Count() >= m_iPortalCount || m_iCellsDone >= MAX_CELLS)
		{
			Finish();
			Save();
		}
		else if (m_iCellsDone - m_iSavedCells >= SAVE_EVERY_CELLS)
		{
			Save();
		}

		return spent;
	}

	//------------------------------------------------------------------------------------------------
	//! Saves a layout part way through mapping, if it got further since it was last saved
	void SaveProgress()
	{
		if (!m_bComplete && m_iCellsDone > m_iSavedCells)
			Save();
	}

	//------------------------------------------------------------------------------------------------
	//! Which areas lie either side of a portal, by asking what is a short step away along each axis
	protected void Record(notnull WorldSubsceneComponent subscene, int portal, vector cell)
	{
		LC_RoomPortal entry = new LC_RoomPortal();
		entry.m_iPortal = portal;
		entry.m_vLocal = cell;

		for (int axis = 0; axis < 3; axis++)
		{
			vector step = Vector(PROBE_M, 0, 0);
			if (axis == 1)
				step = Vector(0, PROBE_M, 0);
			else if (axis == 2)
				step = Vector(0, 0, PROBE_M);

			int before = subscene.FindArea(cell - step);
			int after = subscene.FindArea(cell + step);
			if (before == after || before == LC_Rooms.AREA_NONE || after == LC_Rooms.AREA_NONE)
				continue;

			entry.m_iAreaA = before;
			entry.m_iAreaB = after;
			break;
		}

		m_mByPortal.Set(portal, entry);
		m_aPortals.Insert(entry);
	}

	//------------------------------------------------------------------------------------------------
	//! Steps the cell cursor; false once every cell has been probed
	protected bool Advance()
	{
		m_iCellX++;
		if (m_iCellX < m_iCellsX)
			return true;

		m_iCellX = 0;
		m_iCellY++;
		if (m_iCellY < m_iCellsY)
			return true;

		m_iCellY = 0;
		m_iCellZ++;
		return m_iCellZ < m_iCellsZ;
	}

	//------------------------------------------------------------------------------------------------
	protected void Finish()
	{
		m_bComplete = true;
		m_iMissing = m_iPortalCount - m_aPortals.Count();
		if (m_iMissing < 0)
			m_iMissing = 0;

		Index();
	}

	//------------------------------------------------------------------------------------------------
	//! Drops the portals pathing cannot use and lists the rest per area. Done once a layout is complete, whether
	//! it was mapped or loaded.
	protected void Index()
	{
		// A portal whose two areas could not be established is no use for pathing, and nor is one naming an area
		// the building does not have
		for (int i = m_aPortals.Count() - 1; i >= 0; i--)
		{
			LC_RoomPortal found = m_aPortals[i];
			if (!found.JoinsKnownAreas() || found.m_iAreaA >= m_iAreaCount || found.m_iAreaB >= m_iAreaCount)
				m_aPortals.Remove(i);
		}

		// Each area's portals, by index into m_aPortals, so a path search only looks at the doorways it can use
		m_aAreaPortals.Clear();
		for (int area = 0; area < m_iAreaCount; area++)
		{
			m_aAreaPortals.Insert(new array<int>());
		}

		foreach (int index, LC_RoomPortal portal : m_aPortals)
		{
			m_aAreaPortals[portal.m_iAreaA].Insert(index);
			m_aAreaPortals[portal.m_iAreaB].Insert(index);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Where this building type's layout is saved, or empty for a prefab without a GUID
	protected static string GetPath(string prefab)
	{
		if (!prefab.StartsWith("{") || prefab.IndexOf("}") != 17)
			return string.Empty;

		return DIRECTORY + "/" + prefab.Substring(1, 16) + ".txt";
	}

	//------------------------------------------------------------------------------------------------
	//! Plain text, a line per record: the header, the game version and prefab it was mapped on, the model's
	//! counts and grid, how far mapping got, then one line per portal found
	protected void Save()
	{
		string path = GetPath(m_sPrefab);
		if (path.IsEmpty())
			return;

		FileIO.MakeDirectory(PARENT_DIRECTORY);
		FileIO.MakeDirectory(DIRECTORY);
		FileHandle file = FileIO.OpenFile(path, FileMode.WRITE);
		if (!file)
			return;

		int complete = m_bComplete;
		file.WriteLine(FILE_HEADER + " " + FILE_FORMAT.ToString());
		file.WriteLine(GetGame().GetBuildVersion());
		file.WriteLine(m_sPrefab);
		file.WriteLine(string.Format("%1 %2 %3 %4 %5", m_iAreaCount, m_iPortalCount, m_iCellsX, m_iCellsY, m_iCellsZ));
		file.WriteLine(string.Format("%1 %2 %3 %4 %5 %6", m_iCellX, m_iCellY, m_iCellZ, m_iCellsDone, complete, m_iMissing));
		foreach (LC_RoomPortal portal : m_aPortals)
		{
			vector local = portal.m_vLocal;
			file.WriteLine(string.Format("%1 %2 %3 %4 %5 %6", portal.m_iPortal, portal.m_iAreaA, portal.m_iAreaB, local[0].ToString(-1, 2), local[1].ToString(-1, 2), local[2].ToString(-1, 2)));
		}

		file.Close();
		m_iSavedCells = m_iCellsDone;
	}

	//------------------------------------------------------------------------------------------------
	//! Picks up this type's saved layout, finished or part way through. Only a file that matches this game
	//! version, this prefab and this room model is used, and only if every line of it makes sense; otherwise
	//! the layout is left as Begin made it and mapping starts from nothing.
	bool Load()
	{
		string path = GetPath(m_sPrefab);
		if (path.IsEmpty() || !FileIO.FileExists(path))
			return false;

		FileHandle file = FileIO.OpenFile(path, FileMode.READ);
		if (!file)
			return false;

		bool loaded = Read(file);
		file.Close();
		return loaded;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Read(notnull FileHandle file)
	{
		array<string> fields = {};
		string line;
		if (!ReadFields(file, fields, 3) || fields[0] + " " + fields[1] != FILE_HEADER || fields[2] != FILE_FORMAT.ToString())
			return false;

		if (file.ReadLine(line) < 0 || line.Trim() != GetGame().GetBuildVersion())
			return false;

		if (file.ReadLine(line) < 0 || line.Trim() != m_sPrefab)
			return false;

		array<int> model = {};
		if (!ReadInts(file, fields, model, 5))
			return false;

		if (model[0] != m_iAreaCount || model[1] != m_iPortalCount || model[2] != m_iCellsX || model[3] != m_iCellsY || model[4] != m_iCellsZ)
			return false;

		array<int> progress = {};
		if (!ReadInts(file, fields, progress, 6))
			return false;

		int cellX = progress[0];
		int cellY = progress[1];
		int cellZ = progress[2];
		int cellsDone = progress[3];
		int complete = progress[4];
		int missing = progress[5];
		if (cellX < 0 || cellX >= m_iCellsX || cellY < 0 || cellY >= m_iCellsY || cellZ < 0 || cellZ > m_iCellsZ)
			return false;

		if (cellsDone < 0 || cellsDone > MAX_CELLS || complete < 0 || complete > 1 || missing < 0 || missing > m_iPortalCount)
			return false;

		array<ref LC_RoomPortal> portals = {};
		map<int, ref LC_RoomPortal> byPortal = new map<int, ref LC_RoomPortal>();
		// To the end of the file. A line that is not a portal fails the whole file rather than ending it early, so
		// a file cut short mid-line is mapped again instead of being taken as finished with portals missing.
		while (file.ReadLine(line) >= 0)
		{
			if (!SplitFields(line, fields))
				continue;

			if (fields.Count() != 6)
				return false;

			LC_RoomPortal portal = new LC_RoomPortal();
			portal.m_iPortal = fields[0].ToInt();
			portal.m_iAreaA = fields[1].ToInt();
			portal.m_iAreaB = fields[2].ToInt();
			portal.m_vLocal = Vector(fields[3].ToFloat(), fields[4].ToFloat(), fields[5].ToFloat());
			if (portal.m_iPortal < 0 || portal.m_iPortal >= m_iPortalCount || byPortal.Contains(portal.m_iPortal))
				return false;

			if (!IsAreaOrNone(portal.m_iAreaA) || !IsAreaOrNone(portal.m_iAreaB))
				return false;

			portals.Insert(portal);
			byPortal.Set(portal.m_iPortal, portal);
		}

		m_aPortals = portals;
		m_mByPortal = byPortal;
		m_iCellX = cellX;
		m_iCellY = cellY;
		m_iCellZ = cellZ;
		m_iCellsDone = cellsDone;
		m_iSavedCells = cellsDone;
		m_bLoaded = true;
		if (complete == 1)
		{
			m_bComplete = true;
			m_iMissing = missing;
			Index();
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAreaOrNone(int area)
	{
		return area == LC_Rooms.AREA_NONE || (area >= 0 && area < m_iAreaCount);
	}

	//------------------------------------------------------------------------------------------------
	//! Splits the next line on spaces; false at the end of the file or if it has the wrong number of fields.
	//! An empty field cannot get through, which matters because "".ToInt() throws.
	protected static bool ReadFields(notnull FileHandle file, notnull array<string> fields, int count)
	{
		string line;
		if (file.ReadLine(line) < 0)
			return false;

		SplitFields(line, fields);
		return fields.Count() == count;
	}

	//------------------------------------------------------------------------------------------------
	//! False for a blank line
	protected static bool SplitFields(string line, notnull array<string> fields)
	{
		fields.Clear();
		string trimmed = line.Trim();
		trimmed.Split(" ", fields, true);
		return !fields.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ReadInts(notnull FileHandle file, notnull array<string> fields, notnull array<int> values, int count)
	{
		if (!ReadFields(file, fields, count))
			return false;

		values.Clear();
		foreach (string field : fields)
		{
			values.Insert(field.ToInt());
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	string Describe()
	{
		string state = "mapping";
		if (m_bComplete)
			state = "done";

		if (m_bLoaded)
			state += ", saved";

		return string.Format("%1 areas, %2 portals, %3 usable, %4 unfound, %5 cells, %6", m_iAreaCount, m_iPortalCount, m_aPortals.Count(), m_iMissing, m_iCellsDone, state);
	}
}

//------------------------------------------------------------------------------------------------
//! Occlusion from the engine's room model instead of from traces.
//!
//! Two people in the same room hear each other clearly, with no tracing at all. Two people in different
//! rooms of one building, or one inside a building and one outside it, are muffled by the cheapest path
//! between their areas: an open door costs little, a closed one costs about as much as a wall, and an
//! intact window is not a path at all. Anything else - both outdoors, two different buildings, or a
//! building with no room model - is left to tracing.
class LC_Rooms
{
	static const int AREA_OUTSIDE = 0;
	//! What FindArea and FindPortalByOBB return when they find nothing
	static const int AREA_NONE = 0xFFFF;

	//! Muffle for a closed door or an intact window, matching LC_Occlusion's single obstacle
	protected static const float CLOSED_MUFFLE = 0.6;
	//! Muffle for a wide open doorway
	protected static const float OPEN_MUFFLE = 0.2;
	//! One wide open doorway between them, and close enough to be at it, is treated as nothing at all: no
	//! muffle and no trace, so standing to one side of an open door is clear even though a wall is in the
	//! way. This is what vanilla does, and the reason it sounds right in a doorway: its occlusion is gated
	//! on how enclosed the listener is, and a room standing open to the outside is not enclosed. The cost
	//! of it is vanilla's too - outdoors is a single area, so anyone outdoors within the range below is
	//! equally clear, including someone around the back of the building. Beyond the range the path is an
	//! upper bound again and the trace decides, which is what keeps corners and alleyways muffled.
	protected static const float OPEN_PATH_RANGE_M = 15;
	//! How much of the listener's room a voice excites: all of it from inside the same room, a little from
	//! elsewhere in the building, and next to none from outdoors, where the voice arrives through an opening
	//! rather than filling the room
	protected static const float SHARE_SAME_ROOM = 1;
	protected static const float SHARE_SAME_BUILDING = 0.35;
	protected static const float SHARE_OUTSIDE = 0.1;
	//! A location is rechecked after this long, or once its owner has moved this far
	protected static const int RECHECK_MS = 500;
	protected static const float RECHECK_MOVE_M = 0.5;
	//! But never sooner than this. Anyone running or in a vehicle crosses the distance above every write, and
	//! outdoors every recheck is a sphere query; at this rate a doorway is still noticed within a stride.
	protected static const int RECHECK_MIN_MS = 150;
	//! The same for a silent player, whose room nobody can hear until they speak
	protected static const int SILENT_RECHECK_MIN_MS = 1000;
	protected static const int SILENT_RECHECK_MS = 3000;
	//! Building searches in one write, so a crowd is spread over several frames. The listener goes first.
	protected static const int SEARCH_BUDGET = 3;
	protected int m_iSearchBudget = SEARCH_BUDGET;
	protected bool m_bSearchDenied;
	//! Mapping work per game state write while the local player stands in an unmapped building. A probe costs
	//! about 0.09 us for every portal the building has (28 us in the 310 portal apartment block, 3 us in a
	//! village house), so the cells probed are sized to the building: about 1 ms a write whatever it is,
	//! instead of a fixed 128 cells costing 3.6 ms a write in the apartment.
	protected static const int BUILD_PORTAL_TESTS = 12000;
	protected static const int BUILD_MIN_CELLS = 8;
	protected static const int BUILD_MAX_CELLS = 128;
	protected static const float SEARCH_RADIUS_M = 0.5;

	//! Muffle standing for "no path at all". Anything at or above it means the graph cannot connect the two
	//! areas, which is a reason to trace rather than to silence anybody.
	protected static const float UNREACHABLE = 99;
	//! Doors and windows are read again this often for paths already found, so a door opening or a window
	//! breaking reaches the muffle within a quarter second
	protected static const int PORTAL_RECHECK_MS = 250;
	//! Paths kept at once: one per building and source area in use. An outdoor listener needs one for every
	//! building a nearby speaker is in, and a town spread over more buildings than this re-searches every one
	//! of them every write, so it is set well above any plausible count. Each is a float per area.
	protected static const int MAX_PATHS = 64;
	//! Portal cost tables kept at once: one per building in use. This was 16, half the paths: with more than
	//! 16 occupied buildings within 60 m (a full server in a town), least-recently-used eviction in round robin
	//! order threw out each table just before it was needed again, so every such building had all its portals
	//! read again (four engine calls a portal, 1,240 for the apartment block) and its paths searched again on
	//! every write instead of every PORTAL_RECHECK_MS. It got worse as a session went on and more building types
	//! finished mapping. Each table is a float per usable portal.
	protected static const int MAX_COSTS = 64;

	protected ref map<string, ref LC_RoomLayout> m_mLayouts = new map<string, ref LC_RoomLayout>();
	protected ref array<ref LC_RoomPaths> m_aPaths = {};
	protected ref array<ref LC_RoomCosts> m_aCosts = {};
	//! Last revision handed to a cost table
	protected int m_iCostRevision;
	//! Search scratch, reused rather than rebuilt
	protected ref array<int> m_aQueue = {};
	protected ref array<bool> m_aQueued = {};

	//! Where the sphere query is looking and what it found, since a query callback carries nothing itself
	protected vector m_vQueryPosition;
	protected IEntity m_QueryBuilding;
	protected WorldSubsceneComponent m_QuerySubscene;
	protected int m_iQueryArea;
	//! Entities this query has already walked to: a building's doors and windows are each returned on their
	//! own, and would otherwise each walk up to the building and ask it the same question again
	protected ref array<IEntity> m_aQueryVisited = {};

	protected int m_iBuildSpent;
	//! The layout mapped on the last write, if it is not finished
	protected LC_RoomLayout m_Mapping;

	//------------------------------------------------------------------------------------------------
	//! Updates where this position is, reusing the last answer while it is still fresh. The building the
	//! location was last in is asked first, which answers it for anyone who has not left that building.
	//! \param live someone can hear this position's voice, or it is the listener's own. Anyone else is silent
	//! and only kept roughly current, at a fraction of the rate.
	void Locate(notnull LC_RoomLocation location, vector position, int now, bool live = true)
	{
		int minInterval = RECHECK_MIN_MS;
		int stillInterval = RECHECK_MS;
		if (!live)
		{
			minInterval = SILENT_RECHECK_MIN_MS;
			stillInterval = SILENT_RECHECK_MS;
		}

		int age = now - location.m_iCheckedTick;
		if (age < minInterval)
			return;

		bool moved = vector.DistanceSq(location.m_vCheckedPosition, position) > RECHECK_MOVE_M * RECHECK_MOVE_M;
		if (!moved && age < stillInterval)
			return;

		if (location.m_Subscene && location.m_Building)
		{
			int area = location.m_Subscene.FindArea(location.m_Building.CoordToLocal(position));
			if (area > AREA_OUTSIDE && area != AREA_NONE)
			{
				location.m_iCheckedTick = now;
				location.m_vCheckedPosition = position;
				SetArea(location, area);
				return;
			}
		}

		// The search is the costly part: a world query, with a script call for every static entity it meets.
		// Out of budget, the location stays as it was and stays due, so the next write picks it up - starting
		// with this one, once the writer has seen TakeSearchDenied.
		if (m_iSearchBudget <= 0)
		{
			m_bSearchDenied = true;
			return;
		}

		m_iSearchBudget--;
		location.m_iCheckedTick = now;
		location.m_vCheckedPosition = position;
		Search(location, position);
	}

	//------------------------------------------------------------------------------------------------
	//! Start of a write: the searches Locate may run in it. Writes are at most one a frame.
	void BeginWrite()
	{
		m_iSearchBudget = SEARCH_BUDGET;
		m_bSearchDenied = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a Locate since the last call was due a search and turned away for want of budget; clears it
	bool TakeSearchDenied()
	{
		bool denied = m_bSearchDenied;
		m_bSearchDenied = false;
		return denied;
	}

	//------------------------------------------------------------------------------------------------
	//! Looks for a building whose room model contains this position
	protected void Search(notnull LC_RoomLocation location, vector position)
	{
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		m_vQueryPosition = position;
		m_QueryBuilding = null;
		m_QuerySubscene = null;
		m_iQueryArea = AREA_NONE;
		m_aQueryVisited.Clear();
		world.QueryEntitiesBySphere(position, SEARCH_RADIUS_M, OnQueryEntity, null, EQueryEntitiesFlags.STATIC);
		m_aQueryVisited.Clear();

		if (!m_QuerySubscene)
		{
			location.Clear();
			return;
		}

		if (location.m_Building != m_QueryBuilding || location.m_Subscene != m_QuerySubscene)
		{
			location.m_Layout = null;
			location.m_bLayoutKnown = false;
		}

		location.m_Building = m_QueryBuilding;
		location.m_Subscene = m_QuerySubscene;
		SetArea(location, m_iQueryArea);
	}

	//------------------------------------------------------------------------------------------------
	//! A static entity near the position: walk up to whatever carries the room model, as vanilla's window
	//! damage does, and keep it if the position is inside one of its rooms
	protected bool OnQueryEntity(IEntity entity)
	{
		IEntity parent = entity;
		while (parent)
		{
			// Reached by an earlier entity of this query, which already asked everything above it
			if (m_aQueryVisited.Contains(parent))
				return true;

			m_aQueryVisited.Insert(parent);
			WorldSubsceneComponent subscene = WorldSubsceneComponent.Cast(parent.FindComponent(WorldSubsceneComponent));
			if (subscene)
			{
				int area = subscene.FindArea(parent.CoordToLocal(m_vQueryPosition));
				if (area > AREA_OUTSIDE && area != AREA_NONE)
				{
					m_QueryBuilding = parent;
					m_QuerySubscene = subscene;
					m_iQueryArea = area;
					return false;
				}

				break;
			}

			parent = parent.GetParent();
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetArea(notnull LC_RoomLocation location, int area)
	{
		location.m_iArea = area;
		location.m_fVolume = 0;
		if (location.m_Subscene && area > AREA_OUTSIDE && area != AREA_NONE)
			location.m_fVolume = location.m_Subscene.GetAreaApproxVolume(area);
	}

	//------------------------------------------------------------------------------------------------
	//! Spends this write's probe budget on the building the local player is in, if its type is not mapped
	//! yet. Called once per game state write.
	void Update(notnull LC_RoomLocation listener)
	{
		m_iBuildSpent = 0;
		LC_RoomLayout layout;
		if (listener.IsIndoors())
			layout = GetLayout(listener);

		if (layout && layout.m_bComplete)
			layout = null;

		// Walking out part way through mapping keeps what was found, in case the session ends before the next
		// building of that type
		if (m_Mapping && m_Mapping != layout)
			m_Mapping.SaveProgress();

		m_Mapping = layout;
		if (!layout)
			return;

		int cells = Math.ClampInt(BUILD_PORTAL_TESTS / Math.Max(layout.m_iPortalCount, 1), BUILD_MIN_CELLS, BUILD_MAX_CELLS);
		m_iBuildSpent = layout.Build(listener.m_Building, listener.m_Subscene, cells);
	}

	//------------------------------------------------------------------------------------------------
	//! The layout of the building this location is in, looked up the first time it is needed there
	protected LC_RoomLayout GetLayout(notnull LC_RoomLocation location)
	{
		if (!location.m_bLayoutKnown)
		{
			location.m_Layout = FindLayout(location.m_Building, location.m_Subscene);
			location.m_bLayoutKnown = true;
		}

		return location.m_Layout;
	}

	//------------------------------------------------------------------------------------------------
	//! The layout for this building's type, started the first time we are inside one of them
	protected LC_RoomLayout FindLayout(IEntity building, WorldSubsceneComponent subscene)
	{
		if (!building || !subscene)
			return null;

		string prefab = SCR_ResourceNameUtils.GetPrefabName(building);
		if (prefab.IsEmpty())
			return null;

		LC_RoomLayout layout = m_mLayouts.Get(prefab);
		if (!layout)
		{
			layout = new LC_RoomLayout();
			layout.Begin(prefab, building, subscene);
			if (!layout.m_bComplete)
				layout.Load();

			m_mLayouts.Set(prefab, layout);
			return layout;
		}

		// The map belongs to the prefab, but an instance can carry a different room model under the same name: a
		// placed copy with its mesh swapped, or a destroyed building once its model is gone. Its portal and area
		// numbers mean something else there, so it gets no map, neither used nor added to.
		if (layout.m_iAreaCount != subscene.GetAreaCount() || layout.m_iPortalCount != subscene.GetPortalCount())
			return null;

		return layout;
	}

	//------------------------------------------------------------------------------------------------
	//! How muffled the speaker is for this listener, from the room model alone.
	//! \param distanceSq how far apart they are, squared
	//! \param muffle 0 clear to 1 fully obstructed, only meaningful when this returns true
	//! A muffle above 0 is only ever an upper bound: the caller traces as well and takes whichever is
	//! clearer, since a path cost cannot know whether the two can simply see each other. 0 needs no trace,
	//! because nothing can beat it.
	//! \return false when the room model cannot answer, so tracing alone decides
	bool GetMuffle(notnull LC_RoomLocation listener, notnull LC_RoomLocation speaker, float distanceSq, int now, out float muffle)
	{
		muffle = 0;

		// Both outdoors tells us nothing: a building can still stand between them
		if (!listener.IsIndoors() && !speaker.IsIndoors())
			return false;

		// Whoever is indoors owns the room model both are placed in. With two buildings involved there is
		// no single model to path through.
		LC_RoomLocation inside = listener;
		int listenerArea = listener.m_iArea;
		int speakerArea = AREA_OUTSIDE;
		if (listener.IsIndoors() && speaker.IsIndoors())
		{
			if (listener.m_Building != speaker.m_Building)
				return false;

			speakerArea = speaker.m_iArea;
		}
		else if (!listener.IsIndoors())
		{
			inside = speaker;
			listenerArea = AREA_OUTSIDE;
			speakerArea = speaker.m_iArea;
		}

		if (listenerArea == speakerArea)
			return true;

		LC_RoomLayout layout = GetLayout(inside);
		if (!layout || !layout.m_bComplete || layout.m_aPortals.IsEmpty())
			return false;

		if (speakerArea < 0 || speakerArea >= layout.m_iAreaCount)
			return false;

		LC_RoomPaths paths = FindPaths(inside.m_Subscene, layout, listenerArea, now);
		if (!paths)
			return false;

		float distance = paths.m_aDistance[speakerArea];

		// A pair the graph cannot connect - a doorway probing never found, or a room reachable only through
		// one - is not silenced. It falls back to tracing, which is what happens without a room model at all.
		if (distance >= UNREACHABLE)
			return false;

		// One open doorway, and near enough to be standing at it: clear, and no trace to say otherwise
		if (distance <= OPEN_MUFFLE && distanceSq <= OPEN_PATH_RANGE_M * OPEN_PATH_RANGE_M)
		{
			muffle = 0;
			return true;
		}

		muffle = Math.Min(distance, 1);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! How much of the listener's room this speaker's voice fills, which is what the plugin scales its
	//! reverb send by. A voice from outdoors reaches the room through a doorway or a window: it is heard in
	//! the room, but it does not ring the room the way a voice inside it does.
	//! \param traced set when the room model could not answer and a trace decided the muffle instead
	float GetRoomShare(notnull LC_RoomLocation listener, notnull LC_RoomLocation speaker, float muffle, bool traced)
	{
		// No room to ring
		if (!listener.IsIndoors())
			return 0;

		if (traced)
		{
			// Without a room model the best guess is how much of the voice arrives at all
			float share = 1 - muffle;
			if (share < 0)
				return 0;

			return share;
		}

		if (!speaker.IsIndoors() || listener.m_Building != speaker.m_Building)
			return SHARE_OUTSIDE;

		if (listener.m_iArea == speaker.m_iArea)
			return SHARE_SAME_ROOM;

		return SHARE_SAME_BUILDING;
	}

	//------------------------------------------------------------------------------------------------
	//! Cheapest muffle from one area to every other area of one building, across the portals between them.
	//! Kept per building and source area, so an outdoor listener with speakers in several buildings does not
	//! throw one answer away for the next, and reused across writes: the building's portals are read again
	//! every PORTAL_RECHECK_MS, and the paths are only searched again when one of them has changed. Searching
	//! every write took a full pass over every portal per area; a block of flats has over a hundred of each.
	protected LC_RoomPaths FindPaths(notnull WorldSubsceneComponent subscene, notnull LC_RoomLayout layout, int from, int now)
	{
		if (from < 0 || from >= layout.m_iAreaCount || layout.m_aAreaPortals.Count() < layout.m_iAreaCount)
			return null;

		LC_RoomCosts costs = FindCosts(subscene, layout, now);

		LC_RoomPaths paths;
		LC_RoomPaths oldest;
		foreach (LC_RoomPaths candidate : m_aPaths)
		{
			if (candidate.m_Subscene == subscene && candidate.m_Layout == layout && candidate.m_iFrom == from)
			{
				paths = candidate;
				break;
			}

			// A building that has streamed out leaves its slot free
			if (!oldest || !candidate.m_Subscene || (oldest.m_Subscene && candidate.m_iUsedTick < oldest.m_iUsedTick))
				oldest = candidate;
		}

		if (!paths)
		{
			if (m_aPaths.Count() < MAX_PATHS)
			{
				paths = new LC_RoomPaths();
				m_aPaths.Insert(paths);
			}
			else
			{
				paths = oldest;
			}

			paths.m_Subscene = subscene;
			paths.m_Layout = layout;
			paths.m_iFrom = from;
			paths.m_iRevision = -1;
		}

		paths.m_iUsedTick = now;
		if (paths.m_iRevision != costs.m_iRevision)
		{
			Search(layout, paths, costs.m_aCost);
			paths.m_iRevision = costs.m_iRevision;
		}

		return paths;
	}

	//------------------------------------------------------------------------------------------------
	//! This building's portal costs, read again if they are more than PORTAL_RECHECK_MS old
	protected LC_RoomCosts FindCosts(notnull WorldSubsceneComponent subscene, notnull LC_RoomLayout layout, int now)
	{
		LC_RoomCosts costs;
		LC_RoomCosts oldest;
		foreach (LC_RoomCosts candidate : m_aCosts)
		{
			if (candidate.m_Subscene == subscene && candidate.m_Layout == layout)
			{
				costs = candidate;
				break;
			}

			if (!oldest || !candidate.m_Subscene || (oldest.m_Subscene && candidate.m_iUsedTick < oldest.m_iUsedTick))
				oldest = candidate;
		}

		bool read;
		if (!costs)
		{
			if (m_aCosts.Count() < MAX_COSTS)
			{
				costs = new LC_RoomCosts();
				m_aCosts.Insert(costs);
			}
			else
			{
				costs = oldest;
			}

			costs.m_Subscene = subscene;
			costs.m_Layout = layout;
			costs.m_aCost.Clear();
			read = true;
		}

		costs.m_iUsedTick = now;
		if (!read && now - costs.m_iCheckedTick < PORTAL_RECHECK_MS)
			return costs;

		costs.m_iCheckedTick = now;
		if (ReadCosts(subscene, layout, costs.m_aCost) || read)
		{
			m_iCostRevision++;
			costs.m_iRevision = m_iCostRevision;
		}

		return costs;
	}

	//------------------------------------------------------------------------------------------------
	//! Each usable portal's current cost; true if any differs from what the array held
	protected bool ReadCosts(notnull WorldSubsceneComponent subscene, notnull LC_RoomLayout layout, notnull array<float> costs)
	{
		int count = layout.m_aPortals.Count();
		bool changed = costs.Count() != count;
		costs.Resize(count);
		foreach (int index, LC_RoomPortal portal : layout.m_aPortals)
		{
			float cost = PortalMuffle(subscene, portal.m_iPortal);
			if (cost != costs[index])
			{
				costs[index] = cost;
				changed = true;
			}
		}

		return changed;
	}

	//------------------------------------------------------------------------------------------------
	//! Cheapest path from the source area to every area. An area goes back on the queue only when its
	//! distance improves, so each search looks at a few hundred portal ends rather than every portal once per
	//! area. Every cost is positive, which is what lets it finish.
	protected void Search(notnull LC_RoomLayout layout, notnull LC_RoomPaths paths, notnull array<float> costs)
	{
		int areaCount = layout.m_iAreaCount;
		array<float> distance = paths.m_aDistance;
		distance.Resize(areaCount);
		m_aQueued.Resize(areaCount);
		for (int i = 0; i < areaCount; i++)
		{
			distance[i] = UNREACHABLE;
			m_aQueued[i] = false;
		}

		m_aQueue.Clear();
		m_aQueue.Insert(paths.m_iFrom);
		m_aQueued[paths.m_iFrom] = true;
		distance[paths.m_iFrom] = 0;

		int head;
		while (head < m_aQueue.Count())
		{
			int area = m_aQueue[head];
			head++;
			m_aQueued[area] = false;

			array<int> links = layout.m_aAreaPortals[area];
			foreach (int index : links)
			{
				LC_RoomPortal portal = layout.m_aPortals[index];
				int next = portal.m_iAreaA;
				if (next == area)
					next = portal.m_iAreaB;

				float reached = distance[area] + costs[index];
				if (reached >= distance[next])
					continue;

				distance[next] = reached;
				if (!m_aQueued[next])
				{
					m_aQueue.Insert(next);
					m_aQueued[next] = true;
				}
			}
		}
	}


	//------------------------------------------------------------------------------------------------
	//! What passing through one portal costs. A door reports how open it is; a window reports whether it
	//! blocks sound, and stops blocking once it is broken.
	protected float PortalMuffle(notnull WorldSubsceneComponent subscene, int portal)
	{
		if (!subscene.IsPortalEnabled(portal))
			return CLOSED_MUFFLE;

		if (subscene.IsPortalBlockingSound(portal))
			return CLOSED_MUFFLE;

		if (subscene.IsPortalPassingSound(portal))
			return OPEN_MUFFLE;

		float opening = Math.Clamp(subscene.GetPortalOpening(portal), 0, 1);
		return CLOSED_MUFFLE + (OPEN_MUFFLE - CLOSED_MUFFLE) * opening;
	}

	//------------------------------------------------------------------------------------------------
	//! Probe cells spent on the last write, for the diagnostic line
	int GetBuildSpent()
	{
		return m_iBuildSpent;
	}

	//------------------------------------------------------------------------------------------------
	//! "Barn_01 room 3, 84 m3" or "outdoors"
	string Describe(notnull LC_RoomLocation location)
	{
		if (!location.IsIndoors())
			return "outdoors";

		string prefab = SCR_ResourceNameUtils.GetPrefabName(location.m_Building);
		int lastSlash = prefab.LastIndexOf("/");
		string name = prefab;
		if (lastSlash >= 0)
			name = prefab.Substring(lastSlash + 1, prefab.Length() - lastSlash - 1);

		int volume = Math.Round(location.m_fVolume);
		return name + " room " + location.m_iArea.ToString() + ", " + volume.ToString() + " m3";
	}

	//------------------------------------------------------------------------------------------------
	//! The layout of the building this location is in
	string DescribeLayout(notnull LC_RoomLocation location)
	{
		if (!location.IsIndoors())
			return "none";

		LC_RoomLayout layout = GetLayout(location);
		if (!layout)
			return "none";

		return layout.Describe();
	}

	//------------------------------------------------------------------------------------------------
	//! How open each of the first few portals of this building is, as "index:percent" with B for blocking
	//! sound, S for passing sound and X for disabled. Opening a door and watching this line is how to
	//! confirm the engine keeps portal state up to date.
	string DescribePortals(notnull LC_RoomLocation location, int max = 8)
	{
		if (!location.IsIndoors())
			return "";

		string text;
		WorldSubsceneComponent subscene = location.m_Subscene;
		int count = subscene.GetPortalCount();
		if (count > max)
			count = max;

		for (int i = 0; i < count; i++)
		{
			if (i > 0)
				text += " ";

			int opening = Math.Round(subscene.GetPortalOpening(i) * 100);
			text += i.ToString() + ":" + opening.ToString();
			if (subscene.IsPortalBlockingSound(i))
				text += "B";

			if (subscene.IsPortalPassingSound(i))
				text += "S";

			if (!subscene.IsPortalEnabled(i))
				text += "X";
		}

		return text;
	}
}
