//------------------------------------------------------------------------------------------------
//! Local benchmark for Lima Charlie's per-write costs. Never published. Armed by -lcBench on a dedicated
//! server; logs [LCB] lines and quits.
modded class ArmaReforgerScripted
{
	override bool OnGameStart()
	{
		bool result = super.OnGameStart();
		if (System.IsCLIParam("lcBench") && RplSession.Mode() != RplMode.Client)
			GetCallqueue().CallLater(LCB_Bench.WaitForWorld, 1000, true);

		return result;
	}
}

class LCB_BuildingQuery
{
	array<IEntity> m_aBuildings;
	int m_iWithRooms;

	bool OnBuilding(IEntity entity)
	{
		if (m_aBuildings.Count() >= 200)
			return false;

		if (m_aBuildings.Contains(entity))
			return true;

		if (entity.FindComponent(WorldSubsceneComponent))
		{
			m_iWithRooms++;
			m_aBuildings.Insert(entity);
			return true;
		}

		// A headless server has no room models (none found on GM_Arland, 18 Nov), so houses are also taken by
		// prefab path for the through-walls traces
		string prefab = SCR_ResourceNameUtils.GetPrefabName(entity);
		if (prefab.Contains("Structures/Houses/") && !entity.GetParent())
			m_aBuildings.Insert(entity);

		return true;
	}
}

class LCB_Bench
{
	protected static const int TRACE_PAIRS = 400;
	protected static const int JSON_REPEATS = 500;
	protected static const int FILE_REPEATS = 2000;
	protected static const int PLAYERS = 39;

	protected static ref array<IEntity> s_aBuildings = {};

	//------------------------------------------------------------------------------------------------
	static void WaitForWorld()
	{
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (!gameMode || !gameMode.IsRunning())
			return;

		GetGame().GetCallqueue().Remove(WaitForWorld);
		Run();
		GetGame().RequestClose();
	}

	//------------------------------------------------------------------------------------------------
	protected static void Run()
	{
		Print("[LCB] start", LogLevel.NORMAL);
		BaseWorld world = GetGame().GetWorld();
		vector mins;
		vector maxs;
		world.GetBoundBox(mins, maxs);
		PrintFormat("[LCB] world bounds %1 .. %2", mins, maxs);

		BenchOutdoorTraces(world, mins, maxs);
		GatherBuildings(world, mins, maxs);
		BenchBuildingTraces();
		BenchRooms(world, mins, maxs);
		BenchJson();
		BenchFiles();
		Print("[LCB] done", LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	protected static vector RandomLand(notnull BaseWorld world, vector mins, vector maxs)
	{
		for (int attempt = 0; attempt < 50; attempt++)
		{
			float x = Math.RandomFloat(mins[0], maxs[0]);
			float z = Math.RandomFloat(mins[2], maxs[2]);
			float y = world.GetSurfaceY(x, z);
			if (y > 1)
				return Vector(x, y + 1.6, z);
		}

		return vector.Zero;
	}

	//------------------------------------------------------------------------------------------------
	protected static vector Offset(notnull BaseWorld world, vector from, float distance)
	{
		float angle = Math.RandomFloat(0, Math.PI2);
		float x = from[0] + Math.Cos(angle) * distance;
		float z = from[2] + Math.Sin(angle) * distance;
		return Vector(x, world.GetSurfaceY(x, z) + 1.6, z);
	}

	//------------------------------------------------------------------------------------------------
	//! Random pairs 5 to 60 m apart across the map: the open ground and woodland case
	protected static void BenchOutdoorTraces(notnull BaseWorld world, vector mins, vector maxs)
	{
		array<vector> from = {};
		array<vector> to = {};
		for (int i = 0; i < TRACE_PAIRS; i++)
		{
			vector a = RandomLand(world, mins, maxs);
			from.Insert(a);
			to.Insert(Offset(world, a, Math.RandomFloat(5, 60)));
		}

		RunTraces("outdoor", from, to);
	}

	//------------------------------------------------------------------------------------------------
	protected static void RunTraces(string label, notnull array<vector> from, notnull array<vector> to)
	{
		LC_Occlusion occlusion = new LC_Occlusion();
		array<IEntity> exclude = {};
		int blocked;
		int multiple;
		int start = System.GetTickCount();
		foreach (int i, vector a : from)
		{
			int obstacles = occlusion.CountObstacles(a, to[i], exclude);
			if (obstacles >= 1)
				blocked++;

			if (obstacles >= 2)
				multiple++;
		}

		int ms = System.GetTickCount() - start;
		float perPair = ms * 1000.0 / Math.Max(from.Count(), 1);
		PrintFormat("[LCB] traces %1: %2 pairs in %3 ms = %4 us per pair (both directions when blocked); blocked %5, two or more %6", label, from.Count(), ms, perPair, blocked, multiple);

		// The cheaper call a still-blocked pair makes: one trace, stopping at the first cover
		start = System.GetTickCount();
		foreach (int i, vector a : from)
		{
			occlusion.CountObstacles(a, to[i], exclude, true);
		}

		ms = System.GetTickCount() - start;
		perPair = ms * 1000.0 / Math.Max(from.Count(), 1);
		PrintFormat("[LCB] traces %1 blockedOnly: %2 us per pair", label, perPair);
	}

	//------------------------------------------------------------------------------------------------
	//! Buildings with a room model, found around a few random spots
	protected static void GatherBuildings(notnull BaseWorld world, vector mins, vector maxs)
	{
		LCB_BuildingQuery query = new LCB_BuildingQuery();
		query.m_aBuildings = s_aBuildings;
		for (int i = 0; i < 40 && s_aBuildings.Count() < 200; i++)
		{
			world.QueryEntitiesBySphere(RandomLand(world, mins, maxs), 400, query.OnBuilding, null, EQueryEntitiesFlags.STATIC);
		}

		PrintFormat("[LCB] buildings found: %1, of which with a room model: %2", s_aBuildings.Count(), query.m_iWithRooms);
	}

	//------------------------------------------------------------------------------------------------
	//! From inside a building to 10 to 30 m outside it: the through-walls case
	protected static void BenchBuildingTraces()
	{
		BaseWorld world = GetGame().GetWorld();
		array<vector> from = {};
		array<vector> to = {};
		foreach (IEntity building : s_aBuildings)
		{
			vector a = building.GetOrigin() + Vector(0, 1.6, 0);
			for (int k = 0; k < 2; k++)
			{
				from.Insert(a);
				to.Insert(Offset(world, a, Math.RandomFloat(10, 30)));
			}
		}

		RunTraces("building", from, to);
	}

	//------------------------------------------------------------------------------------------------
	//! LC_Rooms.Locate with no previous building, so every call is the sphere query: outdoors and in buildings
	protected static void BenchRooms(notnull BaseWorld world, vector mins, vector maxs)
	{
		LC_Rooms rooms = new LC_Rooms();
		array<vector> outdoor = {};
		for (int i = 0; i < TRACE_PAIRS; i++)
		{
			outdoor.Insert(RandomLand(world, mins, maxs));
		}

		array<vector> indoor = {};
		foreach (IEntity building : s_aBuildings)
		{
			indoor.Insert(building.GetOrigin() + Vector(0, 1.6, 0));
		}

		TimeLocate(rooms, "outdoor", outdoor);
		TimeLocate(rooms, "building", indoor);
		BenchPortalReads();
	}

	//------------------------------------------------------------------------------------------------
	//! What LC_Rooms.ReadCosts does for one building: four engine calls per portal. Reports the largest
	//! building found and the cost per portal, which is what a cost table refresh (or a cache miss) pays.
	protected static void BenchPortalReads()
	{
		int portals;
		int largest;
		string largestName;
		int start = System.GetTickCount();
		for (int repeat = 0; repeat < 20; repeat++)
		{
			foreach (IEntity building : s_aBuildings)
			{
				WorldSubsceneComponent subscene = WorldSubsceneComponent.Cast(building.FindComponent(WorldSubsceneComponent));
				if (!subscene)
					continue;

				int count = subscene.GetPortalCount();
				for (int portal = 0; portal < count; portal++)
				{
					subscene.IsPortalEnabled(portal);
					subscene.IsPortalBlockingSound(portal);
					subscene.IsPortalPassingSound(portal);
					subscene.GetPortalOpening(portal);
				}

				portals += count;
				if (repeat == 0 && count > largest)
				{
					largest = count;
					largestName = SCR_ResourceNameUtils.GetPrefabName(building);
				}
			}
		}

		int ms = System.GetTickCount() - start;
		float per = ms * 1000.0 / Math.Max(portals, 1);
		PrintFormat("[LCB] portal reads: %1 portals in %2 ms = %3 us per portal (4 calls); largest %4 portals: %5", portals, ms, per, largest, largestName);
	}

	//------------------------------------------------------------------------------------------------
	protected static void TimeLocate(notnull LC_Rooms rooms, string label, notnull array<vector> positions)
	{
		int now = 1000000;
		int indoors;
		int start = System.GetTickCount();
		foreach (vector position : positions)
		{
			LC_RoomLocation location = new LC_RoomLocation();
			rooms.BeginWrite();
			now += 10000;
			rooms.Locate(location, position, now);
			if (location.IsIndoors())
				indoors++;
		}

		int ms = System.GetTickCount() - start;
		float per = ms * 1000.0 / Math.Max(positions.Count(), 1);
		PrintFormat("[LCB] room search %1: %2 searches in %3 ms = %4 us each, %5 found indoors", label, positions.Count(), ms, per, indoors);
	}

	//------------------------------------------------------------------------------------------------
	//! The players array as the writer builds it: each entry on its own, appended once
	protected static string BuildPlayers()
	{
		string json = "{\"v\":9,\"seq\":1,\"inGame\":true,\"players\":[";
		for (int id = 2; id < PLAYERS + 2; id++)
		{
			vector position = Vector(4000 + id, 30, 5000 - id);
			float muffle = 0.6;
			float room = 0.35;
			string player = "{\"id\":" + id.ToString();
			player += ",\"alive\":" + LC_Json.Bool(true);
			player += ",\"pos\":" + LC_Json.Position(position);
			player += ",\"muffle\":" + muffle.ToString(-1, 2);
			player += ",\"room\":" + room.ToString(-1, 2) + "}";
			if (id > 2)
				json += ",";

			json += player;
		}

		return json + "]}";
	}

	//------------------------------------------------------------------------------------------------
	protected static void BenchJson()
	{
		string json;
		int start = System.GetTickCount();
		for (int i = 0; i < JSON_REPEATS; i++)
		{
			json = BuildPlayers();
		}

		int ms = System.GetTickCount() - start;
		float per = ms * 1000.0 / JSON_REPEATS;
		PrintFormat("[LCB] json: %1 players, %2 bytes, %3 us per build", PLAYERS, json.Length(), per);
	}

	//------------------------------------------------------------------------------------------------
	protected static void BenchFiles()
	{
		FileIO.MakeDirectory("$profile:LCBench");
		string json = BuildPlayers();
		string path = "$profile:LCBench/game_state.json";
		int start = System.GetTickCount();
		for (int i = 0; i < FILE_REPEATS; i++)
		{
			FileHandle file = FileIO.OpenFile(path, FileMode.WRITE);
			if (!file)
				continue;

			file.WriteLine(json);
			file.Close();
		}

		int ms = System.GetTickCount() - start;
		float per = ms * 1000.0 / FILE_REPEATS;
		PrintFormat("[LCB] file write: %1 bytes, %2 us per open, write and close", json.Length(), per);

		// A plugin_state of a full server: 39 peers' ranges, a few talkers, two transmissions heard
		string ranges;
		for (int id = 2; id < PLAYERS + 2; id++)
		{
			if (!ranges.IsEmpty())
				ranges += ",";

			ranges += id.ToString() + ":20";
		}

		string state = "{\"v\":9,\"seq\":7,\"gameSeq\":9,\"pluginVersion\":\"2.0.8\",\"inGame\":true,\"tsConnected\":true,\"tsClientId\":12,\"inGameChannel\":true,\"peers\":39,\"selfTalking\":false,\"micMuted\":false,\"talking\":\"3,7,12\",\"ranges\":\"" + ranges + "\",\"radioRx\":\"5,4000.0,30.0,5000.0;\",\"radioHeard\":\"5,123:1,45000,0.82;\"}";
		string statePath = "$profile:LCBench/plugin_state.json";
		FileHandle stateFile = FileIO.OpenFile(statePath, FileMode.WRITE);
		if (stateFile)
		{
			stateFile.WriteLine(state);
			stateFile.Close();
		}

		start = System.GetTickCount();
		for (int i = 0; i < FILE_REPEATS; i++)
		{
			if (!FileIO.FileExists(statePath))
				continue;

			JsonLoadContext load = new JsonLoadContext();
			if (!load.LoadFromFile(statePath))
				continue;

			int seq;
			load.ReadValue("seq", seq);
			string talking;
			load.ReadValue("talking", talking);
			string read;
			load.ReadValue("ranges", read);
		}

		ms = System.GetTickCount() - start;
		per = ms * 1000.0 / FILE_REPEATS;
		PrintFormat("[LCB] plugin_state read: %1 bytes, %2 us per exists, load and three reads", state.Length(), per);

		// The cheaper read: the one line as text, compared with the last; parsed only when it differs
		string last;
		int parses;
		start = System.GetTickCount();
		for (int i = 0; i < FILE_REPEATS; i++)
		{
			FileHandle lineFile = FileIO.OpenFile(statePath, FileMode.READ);
			if (!lineFile)
				continue;

			string line;
			lineFile.ReadLine(line);
			lineFile.Close();
			if (line == last)
				continue;

			last = line;
			parses++;
		}

		ms = System.GetTickCount() - start;
		per = ms * 1000.0 / FILE_REPEATS;
		PrintFormat("[LCB] plugin_state line read and compare (unchanged file): %1 us per read, %2 parses", per, parses);

		start = System.GetTickCount();
		for (int i = 0; i < FILE_REPEATS; i++)
		{
			JsonLoadContext fromText = new JsonLoadContext();
			fromText.LoadFromString(state);
			int textSeq;
			fromText.ReadValue("seq", textSeq);
			string textTalking;
			fromText.ReadValue("talking", textTalking);
			string textRanges;
			fromText.ReadValue("ranges", textRanges);
		}

		ms = System.GetTickCount() - start;
		per = ms * 1000.0 / FILE_REPEATS;
		PrintFormat("[LCB] plugin_state LoadFromString and three reads: %1 us", per);

		// Write cost against size: a lone player's state against a crowd's
		string small = json.Substring(0, 500);
		start = System.GetTickCount();
		for (int i = 0; i < FILE_REPEATS; i++)
		{
			FileHandle smallFile = FileIO.OpenFile(path, FileMode.WRITE);
			if (!smallFile)
				continue;

			smallFile.WriteLine(small);
			smallFile.Close();
		}

		ms = System.GetTickCount() - start;
		per = ms * 1000.0 / FILE_REPEATS;
		PrintFormat("[LCB] file write 500 bytes: %1 us per open, write and close", per);
	}
}
