--!strict
-- The Mihile (client: Michael) line's shared ids, used by every mihile_* lib
local mihile = {}

mihile.kNotStarted = 0
mihile.kStarted = 1
mihile.kCompleted = 2

mihile.job = {
	beginner = 5000,
	first = 5100,
	second = 5110,
	third = 5111,
	fourth = 5112,
}

-- The Soul Shield each advancement wears (Item.wz 1098000-1098003)
mihile.shield = {
	first = 1098000,
	second = 1098001,
	third = 1098002,
	fourth = 1098003,
}

-- The medal of each step, also the item of the titles 29976-29980
mihile.medal = {
	first = 1142399,
	second = 1142400,
	third = 1142401,
	fourth = 1142402,
	fifth = 1142403,
}

mihile.field = {
	ereve = 130000000,
	kerning = 103000000,
}

mihile.npc = {
	empress = 1101000,
	neinheart = 1101002,
	shinsoo = 1101001,
	kiku = 1102000,
}

-- The time limit of the 20807, 20321 and 20412 tests in seconds
mihile.examSeconds = 300

function mihile.isMihile(user: User): boolean
	return math.floor(user.job / 1000) == 5
end

return mihile
