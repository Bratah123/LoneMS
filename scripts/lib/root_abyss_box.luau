--!strict
-- Root Abyss Sealed Boxes (Oko 1064003): the tables CP 263 opens through scripts/item/lottery_<id>

export type LotteryEntry = {
	item: number,
	last: number?,
	count: number?,
	weight: number,
	levels: { number }?,
}

-- GMS boxes add a Mystical Cube (not in v162.4). No odds were published: weights are ours
local kOccultCube = 2711000

-- The published GMS list
local normalHat: { LotteryEntry } = {
	{ item = 1002377, weight = 75 }, -- Green Valhalla Helmet
	{ item = 1002399, weight = 75 }, -- Blue Varr Hat
	{ item = 1002401, weight = 75 }, -- Dark Varr Hat
	{ item = 1002406, last = 1002407, weight = 150 }, -- Red / Blue Arnah Cap
	{ item = 1002381, weight = 75 }, -- Blue Canal Hood
	{ item = 1002646, weight = 75 }, -- Black Polax Hat
	{ item = 1002550, last = 1002551, weight = 150 }, -- Black Garina Hood, Blue Dragon Helmet
	{ item = 1002547, weight = 75 }, -- Red Hunter
	{ item = 1003180, weight = 75 }, -- Halphas Bloody Gear
	{ item = kOccultCube, weight = 175 },
}

-- GMS names no Normal armor: the classic armor GMS lists under Chaos
local normalArmor: { LotteryEntry } = {
	{ item = 1040121, weight = 45 }, -- Blue Neos
	{ item = 1041122, weight = 45 }, -- Green Lucida
	{ item = 1060111, weight = 45 }, -- Black Neos Pants
	{ item = 1061121, last = 1061123, weight = 135 }, -- Green / Purple / Dark Lucida Skirt
	{ item = 1050104, weight = 45 }, -- Red Varuna
	{ item = 1051103, weight = 45 }, -- Red Bazura
	{ item = 1050108, weight = 45 }, -- Red Arzuna
	{ item = 1051105, weight = 45 }, -- Green Armis
	{ item = 1051107, weight = 45 }, -- Red Armis
	{ item = 1050096, weight = 45 }, -- Green Katinas
	{ item = 1051091, weight = 45 }, -- Blue Katte
	{ item = 1052131, weight = 45 }, -- Red Belly Duke
	{ item = 1052071, last = 1052072, weight = 90 }, -- Red Mantle, Black Garina
	{ item = 1052075, last = 1052076, weight = 90 }, -- Blue Dragon Armor, Blue Czar
	{ item = 1052134, weight = 45 }, -- Canopus Suit
	{ item = kOccultCube, weight = 145 },
}

-- The published GMS list
local normalShoesGloves: { LotteryEntry } = {
	{ item = 1072220, weight = 120 }, -- Green Crescent Boots
	{ item = 1072226, weight = 120 }, -- Dark Varr Shoes
	{ item = 1072227, weight = 120 }, -- Red Arnah Shoes
	{ item = 1082139, weight = 120 }, -- Green Korben
	{ item = 1082151, weight = 120 }, -- Green Ciara
	{ item = 1082135, last = 1082136, weight = 240 }, -- Blue / Green Anelin
	{ item = kOccultCube, weight = 160 },
}

-- Ellinia's regular weapon box gave Pinnacle Ring
local normalWeapon: { LotteryEntry } = {
	{ item = 1212055, weight = 30 }, -- Pinnacle Shining Rod
	{ item = 1222050, weight = 30 }, -- Pinnacle Soul Shooter
	{ item = 1232050, weight = 30 }, -- Pinnacle Grim Seeker
	{ item = 1242049, weight = 30 }, -- Pinnacle Hefty Head
	{ item = 1252061, weight = 30 }, -- Pinnacle Kitty Soul Scepter
	{ item = 1302258, weight = 30 }, -- Pinnacle Gladius
	{ item = 1312145, weight = 30 }, -- Pinnacle Counter
	{ item = 1322191, weight = 30 }, -- Pinnacle Heaven's Justice
	{ item = 1332216, weight = 30 }, -- Pinnacle Kanzir
	{ item = 1362083, weight = 30 }, -- Pinnacle Arc-en-ciel
	{ item = 1372170, weight = 30 }, -- Pinnacle Twin Angels
	{ item = 1382202, weight = 30 }, -- Pinnacle Pain Killer
	{ item = 1402187, weight = 30 }, -- Pinnacle Claymore
	{ item = 1412128, weight = 30 }, -- Pinnacle Butterfly
	{ item = 1422131, weight = 30 }, -- Big Pinnacle Maul
	{ item = 1432160, weight = 30 }, -- Pinnacle Omni Pierce
	{ item = 1442211, weight = 30 }, -- Pinnacle Halfmoon
	{ item = 1452198, weight = 30 }, -- Pinnacle Ash Lord
	{ item = 1462186, weight = 30 }, -- Pinnacle Lock
	{ item = 1472207, weight = 30 }, -- Pinnacle Black Event
	{ item = 1482161, weight = 30 }, -- Pinnacle Bloody Claw
	{ item = 1492172, weight = 30 }, -- Pinnacle Queen's Finger
	{ item = 1522087, weight = 30 }, -- Pinnacle Argents
	{ item = 1532091, weight = 30 }, -- Pinnacle Crash
	{ item = 1542065, weight = 30 }, -- Pinnacle Katana
	{ item = 1552065, weight = 30 }, -- Pinnacle Fan
	{ item = 1112794, weight = 60 }, -- Pinnacle Ring
	{ item = kOccultCube, weight = 160 },
}

-- Ellinia's Chaos boxes gave the Root Abyss set and the Sengoku armors
local chaosHat: { LotteryEntry } = {
	{ item = 1003797, last = 1003801, weight = 650 }, -- Royal hats
	{ item = 1003177, last = 1003181, weight = 150 }, -- Bloody Gears
	{ item = kOccultCube, weight = 200 },
	{ item = 2510267, last = 2510271, weight = 5 },
	{ item = 2510311, last = 2510315, weight = 5 },
	{ item = 2510355, weight = 1 },
	{ item = 2510364, weight = 1 },
	{ item = 2510371, weight = 1 },
	{ item = 2510379, weight = 1 },
	{ item = 2510386, weight = 1 },
}

local chaosArmor: { LotteryEntry } = {
	{ item = 1042254, last = 1042258, weight = 300 }, -- Eagle Eye tops
	{ item = 1062165, last = 1062169, weight = 300 }, -- Trixter pants
	{ item = 1052509, last = 1052513, weight = 250 }, -- Sengoku armors
	{ item = 1052161, weight = 25 }, -- Reverse Myst Blue
	{ item = 2510272, weight = 25 }, -- Abyss Taragon Recipe
	{ item = kOccultCube, weight = 100 },
	{ item = 2510273, last = 2510276, weight = 4 },
	{ item = 2510316, last = 2510320, weight = 5 },
	{ item = 2510356, weight = 1 },
	{ item = 2510365, weight = 1 },
	{ item = 2510372, weight = 1 },
	{ item = 2510380, weight = 1 },
	{ item = 2510387, weight = 1 },
}

-- No Root Abyss shoes or gloves exist: the published GMS list
local chaosShoesGloves: { LotteryEntry } = {
	{ item = 1072220, last = 1072222, weight = 90 }, -- Green / Blue / Dark Crescent Boots
	{ item = 1072224, weight = 30 }, -- Blue Varr Shoes
	{ item = 1072227, last = 1072229, weight = 90 }, -- Red / Blue / Green Arnah Shoes
	{ item = 1072213, weight = 30 }, -- Green Katina Boots
	{ item = 1072215, weight = 30 }, -- Red Katina Boots
	{ item = 1072318, weight = 30 }, -- Black Duke Barkin Shoes
	{ item = 1082139, last = 1082140, weight = 60 }, -- Green / Blue Korben
	{ item = 1082151, weight = 30 }, -- Green Ciara
	{ item = 1082153, last = 1082154, weight = 60 }, -- Red / Purple Ciara
	{ item = 1082158, last = 1082159, weight = 60 }, -- Red / Blue Arcina
	{ item = 1082136, weight = 30 }, -- Green Anelin
	{ item = 1082138, weight = 30 }, -- Dark Anelin
	{ item = 1082213, weight = 30 }, -- Black Skellduke
	{ item = 1072268, last = 1072269, weight = 60 }, -- Blue Elemental Shoes, Red Hunter Shoes
	{ item = 1072272, last = 1072273, weight = 60 }, -- Black Garina Shoes, Blue Dragon Boots
	{ item = 1072321, weight = 30 }, -- Canopus Boots
	{ item = 1082163, last = 1082164, weight = 60 }, -- Red Hunter Gloves, Blue Elemental Gloves
	{ item = 1082167, last = 1082168, weight = 60 }, -- Black Garina Gloves, Blue Dragon Gauntlet
	{ item = 1082216, weight = 30 }, -- Canopus Gloves
	{ item = 1082240, weight = 10 }, -- Reverse Hermosa
	{ item = 1082242, weight = 10 }, -- Reverse Lubav
	{ item = 1082287, weight = 10 }, -- Fox Von Leon Gloves
	{ item = 2510281, weight = 10 }, -- Abyss Faraon Recipe
	{ item = 2510285, weight = 10 }, -- Abyss Lubav Recipe
	{ item = kOccultCube, weight = 120 },
	{ item = 2510277, last = 2510280, weight = 4 },
	{ item = 2510282, last = 2510284, weight = 3 },
	{ item = 2510286, weight = 1 },
	{ item = 2510321, last = 2510330, weight = 10 },
	{ item = 2510357, last = 2510358, weight = 2 },
	{ item = 2510366, last = 2510367, weight = 2 },
	{ item = 2510373, last = 2510374, weight = 2 },
	{ item = 2510381, last = 2510382, weight = 2 },
	{ item = 2510388, last = 2510389, weight = 2 },
}

-- Ellinia: Fafnir and Lightning God Ring
local chaosWeapon: { LotteryEntry } = {
	{ item = 1212063, weight = 30 }, -- Fafnir Mana Cradle
	{ item = 1222058, weight = 30 }, -- Fafnir Angelic Shooter
	{ item = 1232057, weight = 30 }, -- Fafnir Death Bringer
	{ item = 1242060, last = 1242061, weight = 60 }, -- Fafnir Split Edge
	{ item = 1252015, weight = 30 }, -- Fafnir Scepter
	{ item = 1302275, weight = 30 }, -- Fafnir Mistilteinn
	{ item = 1312153, weight = 30 }, -- Fafnir Twin Clever
	{ item = 1322203, weight = 30 }, -- Fafnir Guardian Hammer
	{ item = 1332225, weight = 30 }, -- Fafnir Damascus
	{ item = 1342082, weight = 30 }, -- Fafnir Rapid Edge
	{ item = 1362090, weight = 30 }, -- Fafnir Claire Ciel
	{ item = 1372177, weight = 30 }, -- Fafnir Mana Taker
	{ item = 1382208, weight = 30 }, -- Fafnir Mana Crown
	{ item = 1402196, weight = 30 }, -- Fafnir Penitent Tears
	{ item = 1412135, weight = 30 }, -- Fafnir Battle Cleaver
	{ item = 1422140, weight = 30 }, -- Fafnir Lightning Striker
	{ item = 1432167, weight = 30 }, -- Fafnir Brionak
	{ item = 1442223, weight = 30 }, -- Fafnir Moon Glaive
	{ item = 1452205, weight = 30 }, -- Fafnir Wind Chaser
	{ item = 1462193, weight = 30 }, -- Fafnir Windwing Shooter
	{ item = 1472214, weight = 30 }, -- Fafnir Risk Holder
	{ item = 1482168, weight = 30 }, -- Fafnir Perry Talon
	{ item = 1492179, weight = 30 }, -- Fafnir Zeliska
	{ item = 1522094, weight = 30 }, -- Fafnir Dual Windwing
	{ item = 1532098, weight = 30 }, -- Fafnir Lost Cannon
	{ item = 1542063, weight = 30 }, -- Fafnir Raven Ring
	{ item = 1552063, weight = 30 }, -- Fafnir Indigo Flash
	{ item = 1113020, weight = 40 }, -- Lightning God Ring
	{ item = kOccultCube, weight = 120 },
	{ item = 2510287, last = 2510305, weight = 19 },
	{ item = 2510331, last = 2510349, weight = 19 },
	{ item = 2510360, last = 2510363, weight = 4 },
	{ item = 2510369, last = 2510370, weight = 2 },
	{ item = 2510376, last = 2510377, weight = 2 },
	{ item = 2510384, last = 2510385, weight = 2 },
	{ item = 2510391, last = 2510393, weight = 3 },
	{ item = 2510430, last = 2510432, weight = 3 },
	{ item = 2510436, last = 2510437, weight = 2 },
	{ item = 2510476, last = 2510478, weight = 3 },
	{ item = 2510617, last = 2510618, weight = 2 },
	{ item = 2510622, weight = 1 },
	{ item = 2510635, last = 2510637, weight = 3 },
	{ item = 2510652, last = 2510654, weight = 3 },
	{ item = 2510661, last = 2510662, weight = 2 },
	{ item = 2510666, weight = 1 },
	{ item = 2510676, last = 2510677, weight = 2 },
	{ item = 2510681, weight = 1 },
	{ item = 2510689, last = 2510690, weight = 2 },
	{ item = 2510694, weight = 1 },
	{ item = 2510700, weight = 1 },
	{ item = 2510714, last = 2510715, weight = 2 },
	{ item = 2510719, weight = 1 },
}

local tables: { [number]: { LotteryEntry } } = {
	[2028154] = normalHat,
	[2028155] = normalArmor,
	[2028156] = normalShoesGloves,
	[2028161] = normalWeapon,
	[2028162] = chaosHat,
	[2028163] = chaosArmor,
	[2028164] = chaosShoesGloves,
	[2028165] = chaosWeapon,
}

local rootAbyssBox = {}

function rootAbyssBox.open(item: Item): boolean
	local entries = tables[item.id]
	if entries == nil then
		return false
	end
	return item:openLottery(entries)
end

return rootAbyssBox
