--!strict
-- Guon's Lord Pirate party quest (PQuest.img 1204): the run's stages
return {
	fields = { 925100000, 925100100, 925100400, 925100500, 925100600 },
	returnField = 925100700,
	showClock = true,
	partyQuest = {
		pquest = 1204,
		entryFields = { 910002000, 910002010 },
		leaderOnly = true,
		closeBelowMin = true,
		leaderLeave = "continue",
		mobScaling = "party",
		items = { 4001117, 4001120, 4001121, 4001122, 4001123, 4001074 },
		clearRecord = 7044,
	},
	stages = {
		{
			field = 925100000,
			timeLimit = 240,
			expPercent = 2,
			clear = { kind = "kill" },
			exit = { portal = "next00", to = 925100100 },
		},
		{
			field = 925100100,
			timeLimit = 420,
			expPercent = 2,
			clear = { kind = "script" },
			exit = { portal = "next00", to = 925100400 },
			revealReactors = { { name = "treasure1", state = 1 } },
		},
		{
			field = 925100400,
			timeLimit = 300,
			expPercent = 2,
			clear = { kind = "script" },
			exit = { portal = "next00", to = 925100500 },
			revealReactors = { { name = "treasure2", state = 1 } },
		},
		{ field = 925100500, timeLimit = 360, expPercent = 2, clear = { kind = "script" } },
		{ field = 925100600, timeLimit = 120, reward = true },
	},
}
