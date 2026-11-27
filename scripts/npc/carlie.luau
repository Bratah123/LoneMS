--!strict
-- Staff Sergeant Charlie (2010000), Orbis Park, Npc.wz script carlie: the Orbis exchange, 100 monster drops for one random reward
local kCost = 100
local kExp = 500

type Exchange = { item: number, rewards: { { number } } }

local exchanges: { Exchange } = {
	{ item = 4000073, rewards = { { 2000001, 20 }, { 2000003, 15 }, { 2020001, 15 }, { 2010004, 10 }, { 2030000, 15 }, { 4003001, 15 } } },
	{ item = 4000070, rewards = { { 2000002, 30 }, { 2000006, 15 }, { 2020000, 20 }, { 4003000, 5 }, { 2041005, 1 } } },
	{ item = 4000071, rewards = { { 2000002, 30 }, { 2000006, 15 }, { 2020000, 20 }, { 4003000, 5 }, { 2041005, 1 } } },
	{ item = 4000072, rewards = { { 2000002, 30 }, { 2000006, 15 }, { 2020000, 20 }, { 4003000, 5 }, { 2041005, 1 } } },
	{ item = 4000059, rewards = { { 2000003, 20 }, { 2000001, 30 }, { 2010001, 40 }, { 4003001, 20 }, { 2020001, 15 }, { 2040002, 1 } } },
	{ item = 4000060, rewards = { { 2000002, 25 }, { 2000006, 10 }, { 2022000, 5 }, { 4000030, 15 }, { 2040902, 1 } } },
	{ item = 4000061, rewards = { { 2000002, 30 }, { 2000006, 15 }, { 2020000, 20 }, { 4003000, 5 }, { 2041016, 1 } } },
	{ item = 4000058, rewards = { { 2000002, 15 }, { 2010004, 15 }, { 2000003, 25 }, { 4003001, 30 }, { 2040302, 1 } } },
	{ item = 4000062, rewards = { { 2000002, 30 }, { 2000006, 15 }, { 2020000, 20 }, { 4003000, 5 }, { 2040402, 1 } } },
	{ item = 4000081, rewards = { { 2000006, 25 }, { 2020006, 25 }, { 4010004, 8 }, { 4010005, 8 }, { 4010006, 3 }, { 4020007, 2 }, { 4020008, 3 }, { 2040705, 1 } } },
	{ item = 4000048, rewards = { { 2000002, 30 }, { 2000006, 15 }, { 2020000, 20 }, { 4003000, 5 }, { 2040402, 1 } } },
	{ item = 4000055, rewards = { { 2020005, 30 }, { 2020006, 15 }, { 2022001, 30 }, { 4003003, 1 }, { 2040505, 1 } } },
	{ item = 4000050, rewards = { { 2000006, 20 }, { 4010002, 7 }, { 4010001, 7 }, { 4010000, 7 }, { 4010006, 2 }, { 4003000, 5 }, { 2040702, 1 } } },
	{ item = 4000057, rewards = { { 2000006, 20 }, { 4010004, 7 }, { 4010005, 7 }, { 4010006, 3 }, { 4020007, 2 }, { 4020008, 2 }, { 2040705, 1 } } },
	{ item = 4000051, rewards = { { 2002004, 15 }, { 2002005, 15 }, { 2002003, 10 }, { 4001005, 1 }, { 2040502, 1 } } },
	{ item = 4000052, rewards = { { 2000006, 20 }, { 4010004, 7 }, { 4010003, 7 }, { 4010005, 7 }, { 4003002, 1 }, { 2040602, 1 } } },
	{ item = 4000049, rewards = { { 2000006, 25 }, { 2020000, 20 }, { 4020000, 7 }, { 4020001, 7 }, { 4020002, 3 }, { 4020007, 2 }, { 2040708, 1 } } },
	{ item = 4000056, rewards = { { 2000006, 25 }, { 4020005, 7 }, { 4020003, 7 }, { 4020004, 7 }, { 4020008, 2 }, { 2040802, 1 } } },
	{ item = 4000053, rewards = { { 2000006, 30 }, { 4020006, 7 }, { 4020008, 2 }, { 4020007, 2 }, { 2070010, 1 }, { 2040805, 1 } } },
	{ item = 4000076, rewards = { { 2000001, 30 }, { 2000003, 20 }, { 2010001, 40 }, { 4003001, 20 }, { 2040002, 1 } } },
	{ item = 4000054, rewards = { { 2000006, 30 }, { 4020006, 7 }, { 4020008, 2 }, { 4020007, 2 }, { 2041020, 1 } } },
	{ item = 4000069, rewards = { { 2000006, 20 }, { 2020005, 30 }, { 2020006, 15 }, { 2050004, 30 }, { 4003003, 1 }, { 2041002, 1 } } },
	{ item = 4000078, rewards = { { 2000002, 15 }, { 2010004, 15 }, { 2000003, 25 }, { 2050004, 30 }, { 4003001, 30 }, { 2040302, 1 } } },
	{ item = 4000079, rewards = { { 2000006, 25 }, { 2050004, 30 }, { 2022001, 35 }, { 4020000, 8 }, { 4020001, 8 }, { 4020002, 8 }, { 4020007, 2 }, { 2041023, 1 } } },
	{ item = 4000080, rewards = { { 2000006, 35 }, { 4020006, 9 }, { 4020008, 4 }, { 4020007, 4 }, { 2041008, 1 }, { 2070011, 1 } } },
}

local choices: { string } = {}
for _, exchange in exchanges do
	table.insert(choices, `#v{exchange.item}# #t{exchange.item}# x{kCost}`)
end
local row = npc:askMenu("Hey, you there! Bring me #b100#k of a monster's drops and I'll hand you something useful in return. What do you have for me?\r\n#b", choices) + 1
local exchange = exchanges[row]
if exchange == nil then
	return
end
local item = exchange.item
if not npc:askYesNo(`So you'll trade #b{kCost} #t{item}##k? You get one of my rewards, picked at random.`) then
	npc:sayOk("Come back when you've made up your mind.")
	return
end
if not user:hasItem(item, kCost) then
	npc:sayOk(`You don't have #b{kCost} #t{item}##k. Go hunt some more.`)
	return
end
local reward = exchange.rewards[math.random(1, #exchange.rewards)]
local rewardItem, rewardCount = reward[1], reward[2]
if not user:exchange({ [item] = -kCost, [rewardItem] = rewardCount }) then
	npc:sayOk("Make some room in your inventory first.")
	return
end
user:gainExp(kExp, true)
npc:sayOk(`Here, take #b{rewardCount} #t{rewardItem}##k. Bring me more any time.`)
