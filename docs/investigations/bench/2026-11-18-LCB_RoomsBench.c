//------------------------------------------------------------------------------------------------
//! Local benchmark of Lima Charlie's room model in Workbench play mode (a dedicated server has no room models).
//! Never published. Armed by -lcBenchRooms on the Workbench command line; logs [LCB] lines.
#ifdef WORKBENCH
modded class SCR_BaseGameMode
{
	override void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);
		if (System.IsCLIParam("lcBenchRooms"))
			GetGame().GetCallqueue().CallLater(LCB_RoomsBench.Wait, 2000, true);
	}
}
#endif

//------------------------------------------------------------------------------------------------
//! LC_Rooms with its protected parts open to the bench
class LCB_Rooms : LC_Rooms
{
	void AddLayout(string prefab, notnull LC_RoomLayout layout)
	{
		m_mLayouts.Set(prefab, layout);
	}

	LC_RoomLayout LayoutOf(notnull LC_RoomLocation location)
	{
		return GetLayout(location);
	}

	//! One cache miss for this building: every usable portal read, then the path search from outdoors
	void Miss(notnull LC_RoomLocation location, out float readUs, out float searchUs, int repeats)
	{
		LC_RoomLayout layout = GetLayout(location);
		array<float> costs = {};
		LC_RoomPaths paths = new LC_RoomPaths();
		paths.m_iFrom = AREA_OUTSIDE;

		int start = System.GetTickCount();
		for (int i = 0; i < repeats; i++)
		{
			costs.Clear();
			ReadCosts(location.m_Subscene, layout, costs);
		}

		readUs = (System.GetTickCount() - start) * 1000.0 / repeats;

		start = System.GetTickCount();
		for (int i = 0; i < repeats; i++)
		{
			Search(layout, paths, costs);
		}

		searchUs = (System.GetTickCount() - start) * 1000.0 / repeats;
	}
}

//------------------------------------------------------------------------------------------------
//! The same with the caches as they were before 18 Nov: 16 cost tables, 32 path sets. FindPaths and FindCosts
//! are LC_Rooms' own, copied with the old caps.
class LCB_RoomsOld : LCB_Rooms
{
	protected static const int OLD_MAX_PATHS = 32;
	protected static const int OLD_MAX_COSTS = 16;
	protected static const int OLD_PORTAL_RECHECK_MS = 250;

	override protected LC_RoomPaths FindPaths(notnull WorldSubsceneComponent subscene, notnull LC_RoomLayout layout, int from, int now)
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

			if (!oldest || !candidate.m_Subscene || (oldest.m_Subscene && candidate.m_iUsedTick < oldest.m_iUsedTick))
				oldest = candidate;
		}

		if (!paths)
		{
			if (m_aPaths.Count() < OLD_MAX_PATHS)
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

	override protected LC_RoomCosts FindCosts(notnull WorldSubsceneComponent subscene, notnull LC_RoomLayout layout, int now)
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
			if (m_aCosts.Count() < OLD_MAX_COSTS)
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
		if (!read && now - costs.m_iCheckedTick < OLD_PORTAL_RECHECK_MS)
			return costs;

		costs.m_iCheckedTick = now;
		if (ReadCosts(subscene, layout, costs.m_aCost) || read)
		{
			m_iCostRevision++;
			costs.m_iRevision = m_iCostRevision;
		}

		return costs;
	}
}

//------------------------------------------------------------------------------------------------
class LCB_RoomsBench
{
	protected static const int MAX_TYPES = 14;
	protected static const int MAX_MAPPING_MS = 60000;
	protected static const int WRITES = 400;
	protected static const int WRITE_MS = 50;
	protected static bool s_bDone;

	//------------------------------------------------------------------------------------------------
	static void Wait()
	{
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (s_bDone || !gameMode || !gameMode.IsRunning())
			return;

		s_bDone = true;
		GetGame().GetCallqueue().Remove(Wait);
		Run();
	}

	//------------------------------------------------------------------------------------------------
	protected static void Run()
	{
		Print("[LCB] rooms start", LogLevel.NORMAL);
		BaseWorld world = GetGame().GetWorld();
		vector mins;
		vector maxs;
		world.GetBoundBox(mins, maxs);

		array<IEntity> buildings = {};
		LCB_BuildingQuery query = new LCB_BuildingQuery();
		query.m_aBuildings = buildings;
		for (int i = 0; i < 60 && query.m_iWithRooms < 120; i++)
		{
			float x = Math.RandomFloat(mins[0], maxs[0]);
			float z = Math.RandomFloat(mins[2], maxs[2]);
			world.QueryEntitiesBySphere(Vector(x, world.GetSurfaceY(x, z), z), 400, query.OnBuilding, null, EQueryEntitiesFlags.STATIC);
		}

		PrintFormat("[LCB] rooms: buildings found %1, with a room model %2", buildings.Count(), query.m_iWithRooms);

		LCB_Rooms rooms = new LCB_Rooms();
		LCB_RoomsOld oldRooms = new LCB_RoomsOld();
		map<string, ref LC_RoomLayout> layouts = new map<string, ref LC_RoomLayout>();
		int mappingStart = System.GetTickCount();
		array<ref LC_RoomLocation> speakers = {};
		int now = 1000000;
		foreach (IEntity building : buildings)
		{
			WorldSubsceneComponent subscene = WorldSubsceneComponent.Cast(building.FindComponent(WorldSubsceneComponent));
			if (!subscene || subscene.GetPortalCount() <= 0 || subscene.GetAreaCount() <= 1)
				continue;

			string prefab = SCR_ResourceNameUtils.GetPrefabName(building);
			if (prefab.IsEmpty())
				continue;

			LC_RoomLayout layout = layouts.Get(prefab);
			if (!layout)
			{
				if (layouts.Count() >= MAX_TYPES || System.GetTickCount() - mappingStart > MAX_MAPPING_MS)
					continue;

				layout = MapType(prefab, building, subscene);
				if (!layout)
					continue;

				layouts.Set(prefab, layout);
				rooms.AddLayout(prefab, layout);
				oldRooms.AddLayout(prefab, layout);
			}

			if (!layout.m_bComplete || layout.m_aPortals.IsEmpty())
				continue;

			LC_RoomLocation speaker = FindInside(rooms, building, subscene, now);
			if (speaker)
				speakers.Insert(speaker);
		}

		PrintFormat("[LCB] rooms: %1 types mapped or loaded in %2 ms, %3 occupied buildings usable", layouts.Count(), System.GetTickCount() - mappingStart, speakers.Count());

		// One cache miss per building: what the old caps paid on every write for every building past the 16th
		float readSum;
		float searchSum;
		int largestPortals;
		float largestRead;
		float largestSearch;
		foreach (LC_RoomLocation speaker : speakers)
		{
			float readUs;
			float searchUs;
			rooms.Miss(speaker, readUs, searchUs, 50);
			readSum += readUs;
			searchSum += searchUs;
			LC_RoomLayout layout = rooms.LayoutOf(speaker);
			if (layout && layout.m_aPortals.Count() > largestPortals)
			{
				largestPortals = layout.m_aPortals.Count();
				largestRead = readUs;
				largestSearch = searchUs;
			}
		}

		int count = Math.Max(speakers.Count(), 1);
		PrintFormat("[LCB] rooms miss: average portal re-read %1 us + path search %2 us; largest (%3 usable portals) %4 + %5 us", readSum / count, searchSum / count, largestPortals, largestRead, largestSearch);

		// An outdoor listener with a speaker in each building, every write, as the writer asks
		for (int n = 8; n <= speakers.Count(); n += 8)
		{
			Simulate(rooms, oldRooms, speakers, n);
		}

		if (speakers.Count() % 8 != 0)
			Simulate(rooms, oldRooms, speakers, speakers.Count());

		Print("[LCB] rooms done", LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	protected static LC_RoomLayout MapType(string prefab, notnull IEntity building, notnull WorldSubsceneComponent subscene)
	{
		LC_RoomLayout layout = new LC_RoomLayout();
		layout.Begin(prefab, building, subscene);
		bool loaded;
		if (!layout.m_bComplete)
			loaded = layout.Load();

		int cells;
		int start = System.GetTickCount();
		int guard;
		while (!layout.m_bComplete && guard < 100)
		{
			int spent = layout.Build(building, subscene, 20000);
			cells += spent;
			guard++;
			if (spent <= 0)
				break;
		}

		int ms = System.GetTickCount() - start;
		float perCell = 0;
		if (cells > 0)
			perCell = ms * 1000.0 / cells;

		PrintFormat("[LCB] rooms map %1: %2 portals, %3 usable, loaded %4, %5 cells in %6 ms (%7 us a cell)", FileName(prefab), layout.m_iPortalCount, layout.m_aPortals.Count(), loaded, cells, ms, perCell);
		return layout;
	}

	//------------------------------------------------------------------------------------------------
	//! A speaker standing in one of this building's rooms, placed by LC's own Locate
	protected static LC_RoomLocation FindInside(notnull LCB_Rooms rooms, notnull IEntity building, notnull WorldSubsceneComponent subscene, int now)
	{
		vector mins;
		vector maxs;
		building.GetBounds(mins, maxs);
		for (float y = mins[1] + 1.6; y < maxs[1]; y += 3)
		{
			for (float x = mins[0] + 0.5; x < maxs[0]; x += 1.5)
			{
				for (float z = mins[2] + 0.5; z < maxs[2]; z += 1.5)
				{
					vector local = Vector(x, y, z);
					int area = subscene.FindArea(local);
					if (area <= LC_Rooms.AREA_OUTSIDE || area == LC_Rooms.AREA_NONE)
						continue;

					LC_RoomLocation location = new LC_RoomLocation();
					rooms.BeginWrite();
					rooms.Locate(location, building.CoordToParent(local), now);
					if (location.IsIndoors() && location.m_Building == building)
						return location;
				}
			}
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Simulate(notnull LCB_Rooms rooms, notnull LCB_Rooms oldRooms, notnull array<ref LC_RoomLocation> speakers, int count)
	{
		LC_RoomLocation listener = new LC_RoomLocation();
		float newUs = Time(rooms, listener, speakers, count);
		float oldUs = Time(oldRooms, listener, speakers, count);
		PrintFormat("[LCB] rooms outdoor listener, %1 occupied buildings: %2 us a write with 64 caches, %3 us with the old 16/32", count, newUs, oldUs);
	}

	//------------------------------------------------------------------------------------------------
	protected static float Time(notnull LCB_Rooms rooms, notnull LC_RoomLocation listener, notnull array<ref LC_RoomLocation> speakers, int count)
	{
		int now = 2000000;
		int answered;
		int start = System.GetTickCount();
		for (int w = 0; w < WRITES; w++)
		{
			now += WRITE_MS;
			for (int i = 0; i < count; i++)
			{
				float muffle;
				if (rooms.GetMuffle(listener, speakers[i], 900, now, muffle))
					answered++;
			}
		}

		return (System.GetTickCount() - start) * 1000.0 / WRITES;
	}

	//------------------------------------------------------------------------------------------------
	protected static string FileName(string prefab)
	{
		int slash = prefab.LastIndexOf("/");
		if (slash < 0)
			return prefab;

		return prefab.Substring(slash + 1, prefab.Length() - slash - 1);
	}
}
