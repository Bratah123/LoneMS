--!strict
-- Alicia's Ring Boxes (Tower of Oz): the tables CP 263 opens through scripts/item/lottery_<id>

export type LotteryEntry = {
	item: number,
	last: number?,
	count: number?,
	weight: number,
	levels: { number }?,
}

-- The 31 skill rings; a ring's rolled level is cut to its top level
local kFirstRing = 1113098
local kLastRing = 1113128

-- The tiers follow the published lists. No odds were published: the weights are the server's
local lowRanks: { LotteryEntry } = {
	{ item = 2050004, count = 10, weight = 200 }, -- All Cure Potion
	{ item = 2020014, count = 20, weight = 200 }, -- Sunrise Dew
	{ item = 2020013, count = 20, weight = 200 }, -- Reindeer Milk
	{ item = 2000005, count = 10, weight = 150 }, -- Power Elixir
	{ item = 2061000, count = 500, weight = 100 }, -- Arrow for Crossbow
	{ item = 2432503, weight = 150 }, -- Oz Point Pouch (small)
}

local sixthRank: { LotteryEntry } = {
	{ item = 2050004, count = 10, weight = 130 }, -- All Cure Potion
	{ item = 2020014, count = 20, weight = 130 }, -- Sunrise Dew
	{ item = 2020013, count = 20, weight = 120 }, -- Reindeer Milk
	{ item = 2000005, count = 10, weight = 120 }, -- Power Elixir
	{ item = 2432502, weight = 250 }, -- Oz Point Pouch (some)
	{ item = 2711000, weight = 150 }, -- Occult Cube
	{ item = kFirstRing, last = kLastRing, weight = 100, levels = { 100 } },
}

local fifthRank: { LotteryEntry } = {
	{ item = 2050004, count = 10, weight = 90 }, -- All Cure Potion
	{ item = 2020014, count = 20, weight = 90 }, -- Sunrise Dew
	{ item = 2020013, count = 20, weight = 90 }, -- Reindeer Milk
	{ item = 2000005, count = 10, weight = 80 }, -- Power Elixir
	{ item = 2432502, weight = 250 }, -- Oz Point Pouch (some)
	{ item = 2711000, weight = 150 }, -- Occult Cube
	{ item = 2432468, weight = 130 }, -- Broken Box Piece
	{ item = kFirstRing, last = kLastRing, weight = 120, levels = { 60, 30 } },
}

local thirdRanks: { LotteryEntry } = {
	{ item = 2050004, count = 10, weight = 50 }, -- All Cure Potion
	{ item = 2020014, count = 20, weight = 50 }, -- Sunrise Dew
	{ item = 2020013, count = 20, weight = 50 }, -- Reindeer Milk
	{ item = 2000005, count = 10, weight = 50 }, -- Power Elixir
	{ item = 2432464, weight = 250 }, -- Oz Point Pouch (lots)
	{ item = 2711003, weight = 200 }, -- Master Craftsman's Cube
	{ item = 2432468, weight = 200 }, -- Broken Box Piece
	{ item = kFirstRing, last = kLastRing, weight = 150, levels = { 60, 30, 10 } },
}

local topRanks: { LotteryEntry } = {
	{ item = 2432464, weight = 250 }, -- Oz Point Pouch (lots)
	{ item = 2711003, weight = 200 }, -- Master Craftsman's Cube
	{ item = 2711004, weight = 100 }, -- Meister's Cube
	{ item = 2432468, weight = 200 }, -- Broken Box Piece
	{ item = kFirstRing, last = kLastRing, weight = 200, levels = { 50, 30, 15, 5 } },
	{ item = 1032232, weight = 20 }, -- Ocean Glow Earrings
	{ item = 1452229, weight = 15 }, -- Lightseeker
	{ item = 1402224, weight = 15 }, -- Ryude's Sword
}

-- Hidden Ring Box: every ring, never the top level
local hiddenBox: { LotteryEntry } = {
	{ item = kFirstRing, last = kLastRing, weight = 100, levels = { 60, 30, 10 } },
}

local aliciaRingBox = {}

aliciaRingBox.tables = {
	[2028272] = lowRanks, -- 10th Rank
	[2028271] = lowRanks, -- 9th Rank
	[2028270] = lowRanks, -- 8th Rank
	[2028269] = lowRanks, -- 7th Rank
	[2028268] = sixthRank,
	[2028267] = fifthRank,
	[2028266] = thirdRanks, -- 4th Rank
	[2028265] = thirdRanks, -- 3rd Rank
	[2028264] = topRanks, -- 2nd Rank
	[2028263] = topRanks, -- 1st Rank
	[2028273] = hiddenBox,
} :: { [number]: { LotteryEntry } }

-- lottery_<id>: the box's window, or the refusal line it sent
function aliciaRingBox.open(item: Item): boolean
	local entries = aliciaRingBox.tables[item.id]
	if entries == nil then
		return false
	end
	return item:openLottery(entries)
end

return aliciaRingBox
