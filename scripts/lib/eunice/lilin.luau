--!strict

local catalog = require("lib/eunice/catalog")
local cubePrices = require("lib/cube_prices")

type Offer = { id: number, price: number, days: number? }
type Category = { label: string, items: { Offer } }

local cubes: { Offer } = {}
for _, cube in cubePrices.offers do
	table.insert(cubes, { id = cube.id, price = cube.price })
end

local categories: { Category } = {
	{ label = "Cubes", items = cubes },
	{ label = "Scrolls", items = {
		{ id = 2048305, price = 200000 },
		{ id = 2048306, price = 350000 },
		{ id = 2049100, price = 10000 },
		{ id = 2049301, price = 10000 },
		{ id = 2049300, price = 25000 },
		{ id = 2048018, price = 20000 },
		{ id = 2048019, price = 20000 },
		{ id = 2049506, price = 2700 },
		{ id = 2048212, price = 2700 },
	} },
	{ label = "Scrolling Tools", items = {
		{ id = 2532000, price = 25000 },
		{ id = 5610000, price = 5000 },
		{ id = 5610001, price = 6000 },
		{ id = 5640000, price = 40000 },
		{ id = 2531000, price = 50000 },
		{ id = 2530000, price = 17500 },
		{ id = 5534000, price = 10000 },
		{ id = 2530003, price = 50000 },
		{ id = 2532001, price = 50000 },
		{ id = 2533001, price = 200000 },
		{ id = 2470003, price = 5000 },
	} },
	{ label = "Game-enhancing", items = {
		{ id = 5040004, price = 5000, days = 7 },
		{ id = 5130000, price = 400 },
		{ id = 5133000, price = 200 },
		{ id = 5510000, price = 200 },
		{ id = 2003555, price = 5000 },
		{ id = 2048400, price = 10000 },
		{ id = 2048403, price = 10000 },
	} },
	{ label = "Hired Merchants", items = {
		{ id = 5030000, price = 2700, days = 7 },
		{ id = 5030001, price = 9900, days = 30 },
		{ id = 5030002, price = 2700, days = 7 },
		{ id = 5030003, price = 9900, days = 30 },
	} },
	{ label = "ETC", items = {
		{ id = 3011000, price = 2250 },
		{ id = 5220000, price = 1000 },
		{ id = 5220100, price = 30000 },
		{ id = 5220084, price = 10000 },
	} },
	{ label = "Messaging", items = {
		{ id = 5071000, price = 100 },
		{ id = 5072000, price = 990 },
		{ id = 5076000, price = 1150 },
	} },
}

local lilin = {}

function lilin.open(speaker: Npc, player: User)
	local choices = {}
	for _, category in categories do
		table.insert(choices, category.label)
	end
	local choice = speaker:askMenu(`Hi, I like #rCash#k. Maybe you could trade me some of your #r{player.maplePoint} Cash#k? I have lots of great items for you...\r\n#b`, choices)
	local category = categories[choice + 1]
	local rows = {}
	for _, item in category.items do
		local period = if item.days then ` ({item.days} days)` else ""
		table.insert(rows, `#i{item.id}##t{item.id}#{period} #r({item.price} Cash)#b`)
	end
	local item = category.items[speaker:askMenu("Which item would you like?\r\n#b", rows) + 1]
	catalog.buy(speaker, player, item.id, item.price, "maplePoint", if item.days then item.days * 1440 else nil)
end

return lilin
