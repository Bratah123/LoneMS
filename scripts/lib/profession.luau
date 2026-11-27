--!strict
-- Professions: the Ardentmill masters, Grant, the production tools, Dello
local text = require("lib/text")

local profession = {}

local kNotStarted = 0
local kStarted = 1
local kCompleted = 2

profession.skill = {
	herbalism = 92000000,
	mining = 92010000,
	smithing = 92020000,
	accessory = 92030000,
	alchemy = 92040000,
}
local skill = profession.skill

-- Master of X quest 7930 + 5 * family + level - 5, families in this order
local families = { skill.herbalism, skill.mining, skill.smithing, skill.accessory, skill.alchemy }

profession.field = {
	ardentmill = 910001000,
	herbField = 910001001,
	mine = 910001002,
}

local npcs = {
	grant = 9031000,
	saffron = 9031001,
	cole = 9031002,
	gere = 9031003,
	intaglio = 9031004,
	ally = 9031005,
	nack = 9031007,
}

local learnFee = 5000
-- The fee to raise a profession from the level used as the index
local levelUpFees = { 1000, 5000, 25000, 40000, 60000, 85000, 115000, 150000, 190000 }

type Info = {
	name: string,
	master: number,
	gathering: boolean,
	about: { string },
}

local infos: { [number]: Info } = {
	[skill.herbalism] = {
		name = "Herbalism",
		master = npcs.saffron,
		gathering = true,
		about = {
			"Herbalism lets you gather herbs in the fields of Maple World and press them into oil. Approach an herb and press the Space bar to harvest it.",
			"Smithing, Accessory Crafting and Alchemy all use herbs and oil. You need Herbalism before you can learn #bAlchemy#k.",
		},
	},
	[skill.mining] = {
		name = "Mining",
		master = npcs.cole,
		gathering = true,
		about = {
			"Mining's simple. Find a vein, press the Space bar and swing that pick. Then you smelt the ore into something useful.",
			"Smithing and Accessory Crafting can't do a thing without ore. You need Mining before you learn either of 'em.",
		},
	},
	[skill.smithing] = {
		name = "Smithing",
		master = npcs.gere,
		gathering = false,
		about = {
			"Smithing lets you forge your own armor and weapons from the ore and oil you gather. Craft at the #bSmithing Anvil#k here in Ardentmill.",
			"You need #bMining#k before you can learn Smithing, and you can only learn one crafting profession.",
		},
	},
	[skill.accessory] = {
		name = "Accessory Crafting",
		master = npcs.intaglio,
		gathering = false,
		about = {
			"Accessory Crafting lets you set jewels into rings, pendants, earrings and face accessories. Craft at the #bJewelry Machine#k here in Ardentmill.",
			"You need #bMining#k before you can learn Accessory Crafting, and you can only learn one crafting profession.",
		},
	},
	[skill.alchemy] = {
		name = "Alchemy",
		master = npcs.ally,
		gathering = false,
		about = {
			"Alchemy lets you brew potions, extract materials from equipment and fuse items together. Study at the #bAlchemy Tome#k here in Ardentmill.",
			"You need #bHerbalism#k before you can learn Alchemy, and you can only learn one crafting profession.",
		},
	},
}

function profession.name(skillId: number): string
	return infos[skillId].name
end

local function sayPages(npc: Npc, pages: { string })
	for index, page in pages do
		if index == #pages then
			npc:sayOk(page)
		else
			npc:sayNext(page)
		end
	end
end

-- The intro pages, then an accept on the last one
local function askPages(npc: Npc, pages: { string }): boolean
	for index = 1, #pages - 1 do
		npc:sayNext(pages[index])
	end
	return npc:askAccept(pages[#pages])
end

-- A count per day in one QuestEx key, stored as <yyyymmdd>x<count>
local function today(): string
	return os.date("%Y%m%d")
end

local function dailyUses(record: Quest, key: string): number
	local date, count = string.match(record:getEx(key), "^(%d+)x(%d+)$")
	if date ~= today() or count == nil then
		return 0
	end
	return tonumber(count) or 0
end

local function addDailyUse(record: Quest, key: string)
	record:setEx(key, `{today()}x{dailyUses(record, key) + 1}`)
end

-- Saffron's and Cole's lecture quests, Quest.wz Say text
type QuestTalk = {
	offer: { string },
	accepted: { string },
	declined: string,
	missing: string,
	finished: { string },
}

local lectures: { [number]: { [number]: QuestTalk } } = {
	[skill.herbalism] = {
		[3195] = {
			offer = { "Oh, are you here to learn about Herbalism?" },
			accepted = {
				"Once you learn Harvesting, the #b#t1502000##k, your primary piece of Herbalism equipment, will always be equipped. If you have more than one #b#t1502000##k, the first one in your inventory will be used.",
				"Press Space bar near #bherbs#k to harvest them.",
				"Okay, take the portal on the right side of town and gather #b#t4022022##k from my Herb Field.",
			},
			declined = "Ah, okay, sorry! Just...if you change your mind, let me know, all right?",
			missing = "Take the portal on the right side of town and gather #b#t4022022##k from my Herb Field.",
			finished = { "Oh, well done!", "Okay, now I'll teach you to extract oil from herbs. Tell me when you're ready." },
		},
		[3196] = {
			offer = { "All right, let's extract some oil! Are you ready?" },
			accepted = {
				"Go back to my Herb Field and gather #b#t4022022##k. Come back after you open the Profession window (hotkey B) and make #b#t4023022##k.",
				"You can purchase #b#t4024000##k from #b#p9031007##k to hold the oil.",
			},
			declined = "L-let me know when you're ready!",
			missing = "Go back to my Herb Field and gather #b#t4022022##k. Come back after you open the Profession window (hotkey B) and make #b#t4023022##k.",
			finished = {
				"Oh, I hope it wasn't too hard...",
				"You can use oils in Smithing, Accessory Crafting, and Alchemy. The bag I gave you is just for holding herbs and oil. Please make good use of it!",
				"Y-you're off to a good start! The best thing to do now is start harvesting herbs in the various hunting grounds of the world... Oh! And you can buy a ticket to my Herb Field from Ramsey whenever you want.",
			},
		},
	},
	[skill.mining] = {
		[3197] = {
			offer = { "Let's you and me talk Mining, arright?" },
			accepted = {
				"Once you learn Mining, the #b#t1512000##k, your primary piece of Mining equipment, will always be equipped. If you have more than one #b#t1512000##k, the first one in your inventory will be used.",
				"Press Space bar near #bVeins#k to harvest them.",
				"Okay! Take the portal to the right and mine #b#t4010008##k from my mine.",
			},
			declined = "Huh? If you don't wanna learn, what you talking to me for?",
			missing = "Take the portal on the far right and get me #b1 #t4010008##k.",
			finished = { "Huh. Finding that #t4010008# didn't cause you any trouble, did it?", "Okay then. Let's give smelting a shot." },
		},
		[3198] = {
			offer = { "You ready to learn how to smelt ore?" },
			accepted = {
				"Go back to my mine and mine #b#t4010008##k. You can open the Profession window with B and make #b#t4011009##k.",
				"You're gonna need a #b#t4024004##k from #b#p9031007##k to actually smelt the ore, though.",
			},
			declined = "They won't smelt themselves, you know.",
			missing = "Go back to my mine and mine #b#t4010008##k. You can open the Profession window with B and make #b#t4011009##k.",
			finished = {
				"You're pretty quick, you know that?",
				"Smelted minerals are used in all sorts of crafts, like Smithing, Accessory Crafting, and Alchemy, t'name a few...er, all of 'em. This bag is for holding the minerals you Mine. Keep it safe!",
				"Now, get out there and start Mining! If you ever wanna use my own private Mine, you can buy a ticket from Ramsey.",
			},
		},
	},
}

local function offerQuest(npc: Npc, quest: Quest, talk: QuestTalk)
	if not askPages(npc, talk.offer) then
		npc:sayOk(talk.declined)
		return
	end
	if not quest:start(npc.id) then
		npc:sayOk("Hm, you are not ready for this yet.")
		return
	end
	sayPages(npc, talk.accepted)
end

-- A quest whose WZ act does the work: complete it with its Say text
local function finishWzQuest(npc: Npc, quest: Quest, talk: QuestTalk)
	if not quest:canComplete(npc.id) then
		npc:sayOk(talk.missing)
		return
	end
	if not quest:complete(npc.id) then
		npc:sayOk("Make some room in your inventory first, then come back to me.")
		return
	end
	sayPages(npc, talk.finished)
end

-- The started or startable lecture of the master, true when it talked
local function lectureTalk(npc: Npc, user: User, skillId: number): boolean
	local quests = lectures[skillId]
	if quests == nil or user:professionLevel(skillId) == 0 then
		return false
	end
	for id, talk in quests do
		local quest = user:quest(id)
		if quest.state == kStarted then
			finishWzQuest(npc, quest, talk)
			return true
		end
	end
	for id, talk in quests do
		local quest = user:quest(id)
		if quest.state == kNotStarted and quest:canStart(npc.id) then
			offerQuest(npc, quest, talk)
			return true
		end
	end
	return false
end

local function learnTalk(npc: Npc, user: User, skillId: number)
	local info = infos[skillId]
	local choice = npc:askMenu(`What can I do for you?`, {
		`Tell me about {info.name}.`,
		`I want to learn {info.name}. (#b{text.commas(learnFee)} mesos#k)`,
	})
	if choice == 0 then
		sayPages(npc, info.about)
		return
	end
	if not npc:askYesNo(`Learning {info.name} costs #b{text.commas(learnFee)} mesos#k. Remember, you can learn only 3 professions: both gathering skills and one crafting skill. Do you want to learn it?`) then
		npc:sayOk("Take your time. Come back when you have made up your mind.")
		return
	end
	if user.money < learnFee then
		npc:sayOk(`You need #b{text.commas(learnFee)} mesos#k to learn {info.name}.`)
		return
	end
	local refusal = user:learnProfession(skillId)
	if refusal ~= nil then
		npc:sayOk(refusal)
		return
	end
	user:gainMoney(-learnFee)
	if info.gathering then
		npc:sayOk(`You are now a student of {info.name}! Talk to me again, and I will give you your first lesson.`)
	else
		npc:sayOk(`You have learned {info.name}! Open the Profession window (hotkey B) to see what you can craft. When your mastery is full, come back to me to level up.`)
	end
end

local function statusText(user: User, skillId: number): string
	local info = infos[skillId]
	local level = user:professionLevel(skillId)
	local max = user:professionMaxProficiency(skillId)
	local mastery = if max > 0 and level < 10 then `, mastery #b{text.commas(user:professionProficiency(skillId))} / {text.commas(max)}#k` else ""
	return `Your {info.name} is #bLv. {level}#k{mastery}. Fatigue: #b{user.fatigue} / 200#k.`
end

local function levelUpTalk(npc: Npc, user: User, skillId: number)
	local info = infos[skillId]
	local level = user:professionLevel(skillId)
	local fee = levelUpFees[level]
	if fee == nil then
		if info.gathering then
			npc:sayOk(`You have mastered {info.name}. There is nothing more I can teach you.`)
		else
			npc:sayOk(`Beyond Lv. 10, you become a Master Craftsman and then a Meister by crafting alone. Keep crafting {info.name}!`)
		end
		return
	end
	if not npc:askYesNo(`{statusText(user, skillId)}\r\n\r\nRaising your {info.name} to Lv. {level + 1} costs #b{text.commas(fee)} mesos#k. Shall we begin?`) then
		npc:sayOk("Come back whenever you are ready.")
		return
	end
	if user.money < fee then
		npc:sayOk(`You need #b{text.commas(fee)} mesos#k to level up.`)
		return
	end
	local refusal = user:levelUpProfession(skillId)
	if refusal ~= nil then
		npc:sayOk(refusal)
		return
	end
	user:gainMoney(-fee)
	npc:sayOk(`Splendid! Your {info.name} is now #bLv. {level + 1}#k.`)
end

local function forgetTalk(npc: Npc, user: User, skillId: number)
	local info = infos[skillId]
	if not npc:askYesNo(`Do you really want to forget #r{info.name}#k? Its level and mastery will be lost, and so will every recipe you learned for it. If you learn it again, you start over from Lv. 1.`) then
		npc:sayOk("A wise choice. Keep at it!")
		return
	end
	local refusal = user:forgetProfession(skillId)
	if refusal ~= nil then
		npc:sayOk(refusal)
		return
	end
	npc:sayOk(`You have forgotten {info.name}.`)
end

-- A master's talk: lectures first, then learn, level up and forget
function profession.masterTalk(npc: Npc, user: User, skillId: number)
	if lectureTalk(npc, user, skillId) then
		return
	end
	local info = infos[skillId]
	if user:professionLevel(skillId) == 0 then
		learnTalk(npc, user, skillId)
		return
	end
	local choices = { `Level up my {info.name}.`, `How is my {info.name}?`, `Tell me about {info.name}.`, `I want to forget {info.name}.` }
	local away = user.fieldId ~= profession.field.ardentmill
	if away then
		table.insert(choices, "Take me back to Ardentmill.")
	end
	local choice = npc:askMenu("What can I do for you?", choices)
	if choice == 0 then
		levelUpTalk(npc, user, skillId)
	elseif choice == 1 then
		npc:sayOk(statusText(user, skillId))
	elseif choice == 2 then
		sayPages(npc, info.about)
	elseif choice == 3 then
		forgetTalk(npc, user, skillId)
	elseif away and choice == 4 then
		user:warp(profession.field.ardentmill)
	end
end

-- CWvsContext::UI_Open 0x16AFBC0 type 42 (case 23) creates CUIMakingSkill
local kProfessionWindowUi = 42

-- A production tool: the Profession window for the user who knows its skill
function profession.openTool(npc: Npc, user: User, skillId: number)
	local info = infos[skillId]
	if user:professionLevel(skillId) == 0 then
		npc:sayOk(`You need to learn #b{info.name}#k from #b#p{info.master}##k before you can use this.`)
		return
	end
	user:openUI(kProfessionWindowUi)
end

-- Grant's Master of X quests, the proof each one takes
type MasterQuest = {
	skill: number,
	level: number,
	items: { number },
	count: number,
	offer: { string },
	accepted: string,
	declined: string,
}

local masterQuests: { [number]: MasterQuest } = {}

local powders = { 4007003, 4007004, 4007001, 4007006, 4007007 }
local refineSources = {
	[skill.herbalism] = {
		{ 4022008, 4022009, 4022010 },
		{ 4022011, 4022012 },
		{ 4022013, 4022014 },
		{ 4022015, 4022016 },
		{ 4022017, 4022018 },
	},
	[skill.mining] = {
		{ 4010002, 4004002, 4020003 },
		{ 4010006, 4020006 },
		{ 4020007, 4020002 },
		{ 4020000, 4004000 },
		{ 4004004, 4020008 },
	},
}
-- Quest.wz QuestInfo 7940-7949: warrior, magician, bowman, thief, pirate
local craftedProofs = {
	[skill.smithing] = {
		{ 1082105, 1082100, 1082108, 1082097, 1082204 },
		{ 1082117, 1082123, 1082112, 1082120, 1082207 },
		{ 1082130, 1082134, 1082127, 1082144, 1082210 },
		{ 1082141, 1082154, 1082160, 1082138, 1082213 },
		{ 1082168, 1082164, 1082163, 1082167, 1082216 },
	},
	[skill.accessory] = {
		{ 1112546, 1112547, 1112548, 1112549, 1112546 },
		{ 1112552, 1112553, 1112554, 1112555, 1112552 },
		{ 1112559, 1112560, 1112561, 1112562, 1112559 },
		{ 1112564, 1112565, 1112566, 1112567, 1112564 },
		{ 1112570, 1112571, 1112572, 1112573, 1112570 },
	},
}
local potions = { 2003003, 2003004, 2003005, 2003006, 2003007 }
local kPotionCount = 100

local gatherOffers = {
	function(name: string, item: number): { string }
		return {
			`I've called you here to help you fully master {name}. However, you need to prove your determination first. I want you to bring me a #b#t{item}##k.`,
			"This should be easy if you've been practicing. How about it?",
		}
	end,
	function(_: string, item: number): { string }
		return { `You know why you're here. As before, I need proof of your determination. This time, bring me a #b#t{item}##k.` }
	end,
	function(_: string, item: number): { string }
		return { `Back already. Bring me 1 #b#t{item}##k this time.` }
	end,
	function(_: string, item: number): { string }
		return { `This is your fourth time, right? You're making good progress now. For this one, bring me #b#t{item}##k.` }
	end,
	function(_: string, item: number): { string }
		return { `You've come a long way, friend. This is the last challenge I have for you now. Bring me 1 #b#t{item}##k.` }
	end,
}

local function itemList(items: { number }): string
	local names = {}
	for _, item in items do
		table.insert(names, `#r#t{item}##k`)
	end
	if #names == 1 then
		return names[1]
	end
	local last = table.remove(names) :: string
	return `{table.concat(names, ", ")}{if #names > 1 then "," else ""} or {last}`
end

local kClassNames = { "Warrior", "Magician", "Bowman", "Thief", "Pirate" }

local function classList(items: { number }): string
	local lines = {}
	for index, item in items do
		table.insert(lines, `{kClassNames[index]}: #b#i{item}# #t{item}##k`)
	end
	return table.concat(lines, "\r\n")
end

for family, skillId in families do
	local name = infos[skillId].name
	for step = 1, 5 do
		local id = 7930 + 5 * (family - 1) + step - 1
		local level = 4 + step
		local quest: MasterQuest
		if refineSources[skillId] ~= nil then
			local powder = powders[step]
			quest = {
				skill = skillId,
				level = level,
				items = { powder },
				count = 1,
				offer = gatherOffers[step](name, powder),
				accepted = `#b#t{powder}##k can be obtained by refining {itemList(refineSources[skillId][step])}. Since they are rather rare, it will require some patience. I wish you luck.`,
				declined = if step == 1
					then "Sure, come back whenever. We have all the time in the world, after all."
					elseif step == 2 then `You must devote yourself to {name} in order to master it. Come back when you can make that commitment.`
					else "You must train your skills diligently. Come back when you have the time.",
			}
		elseif craftedProofs[skillId] ~= nil then
			local items = craftedProofs[skillId][step]
			quest = {
				skill = skillId,
				level = level,
				items = items,
				count = 1,
				offer = {
					`Welcome! I appreciate you taking time from your {name} to come here.`,
					`I've called you here to help you fully master {name}.`,
					"Bring me the item I request, and you will be ready for the next level. How about it?",
				},
				accepted = `Yes, good thinking. Craft the item that fits your job and bring it to me:\r\n\r\n{classList(items)}`,
				declined = "I see. Well, come back when you have the time.",
			}
		else
			local potion = potions[step]
			quest = {
				skill = skillId,
				level = level,
				items = { potion },
				count = kPotionCount,
				offer = {
					`Welcome! I appreciate you taking time from your {name} to come here.`,
					`I've called you here to help you fully master {name}.`,
					"Bring me the item I request, and you will be ready for the next level. How about it?",
				},
				accepted = `Yes, good thinking. Just bring me #b{kPotionCount} #t{potion}##k.`,
				declined = "I see. Well, come back when you have the time.",
			}
		end
		masterQuests[id] = quest
	end
end

local function heldProof(user: User, quest: MasterQuest): number?
	for _, item in quest.items do
		if user:hasItem(item, quest.count) then
			return item
		end
	end
	return nil
end

-- The end of a Master of X quest (q7930e-q7954e and Grant's talk)
function profession.finishMasterQuest(npc: Npc, user: User, quest: Quest)
	local master = masterQuests[quest.id]
	if master == nil then
		return
	end
	local info = infos[master.skill]
	local item = heldProof(user, master)
	if quest.state ~= kStarted or item == nil or not quest:canComplete(npc.id) then
		if #master.items > 1 then
			npc:sayOk(`Craft the item that fits your job and bring it to me:\r\n\r\n{classList(master.items)}`)
		else
			npc:sayOk(`Bring me #b{master.count} #t{master.items[1]}##k, and you will be ready for the next level.`)
		end
		return
	end
	-- Only the single-item quests demand their item in Quest.wz Check
	local demandedByWz = #master.items == 1
	if not demandedByWz and not user:removeItem(item :: number, master.count) then
		return
	end
	if not quest:complete(npc.id) then
		if not demandedByWz then
			user:gainItem(item :: number, master.count)
		end
		return
	end
	if demandedByWz then
		user:removeItem(item :: number, master.count)
	end
	if master.level < 9 then
		npc:sayOk(`Excellent work! Raise your {info.name} to Lv. {master.level + 1} with #b#p{info.master}##k, and come see me again once you reach Lv. {master.level + 1}.`)
	else
		npc:sayOk(`Excellent work! You are so close to mastering {info.name}! Raise it to Lv. 10 with #b#p{info.master}##k.`)
	end
end

local function offerMasterQuest(npc: Npc, quest: Quest)
	local master = masterQuests[quest.id]
	if not askPages(npc, master.offer) then
		npc:sayOk(master.declined)
		return
	end
	if not quest:start(npc.id) then
		npc:sayOk("Hm, you are not ready for this yet.")
		return
	end
	npc:sayOk(master.accepted)
end

-- Grant's Gift 2552 / 2553: the Novice ticket to the secret patch
local gifts: { [number]: { ticket: number, start: string, given: string } } = {
	[2552] = {
		ticket = 4001482,
		start = "Your life as an Herbalist begins! Here is a little gift to get you started.",
		given = "That is a #b#t4001482##k. You can purchase more from #b#p9031007##k if you wish to visit the secret herb patch again later.\r\nWhy not go in and take a look? The entrance is the #rportal on the far right of Ardentmill's lower level#k.",
	},
	[2553] = {
		ticket = 4001480,
		start = "Your life as a Miner begins! Here is a little gift to get you started.",
		given = "That is a #b#t4001480##k. You can purchase more from #b#p9031007##k if you wish to visit the secret mine again later.\r\nWhy not go in and take a look? The entrance is the #rportal on the far right of Ardentmill's lower level#k.",
	},
}

-- q2552s / q2553s and Grant's talk: give the ticket and complete
function profession.grantGift(npc: Npc, user: User, quest: Quest)
	local gift = gifts[quest.id]
	if gift == nil or quest.state == kCompleted then
		return
	end
	npc:sayNext(gift.start)
	if not user:canHold(gift.ticket) then
		npc:sayOk("Your Etc inventory is full. Make some room and talk to me again.")
		return
	end
	if quest.state == kNotStarted and not quest:start(npc.id) then
		return
	end
	if not quest:complete(npc.id) then
		return
	end
	user:gainItem(gift.ticket, 1)
	npc:sayOk(gift.given)
end

-- For Beginner Herbalists 7955 / For Beginner Miners 7956: one bag of the two
local beginnerBags: { [number]: { other: number, bag: number, items: { [number]: number }, meso: number, offer: string, accepted: string, declined: string } } = {
	[7955] = {
		other = 7956,
		bag = 4330000,
		items = { [4022000] = 10, [4022001] = 10, [4022023] = 10 },
		meso = 10000,
		offer = "I see you learned the basics of Harvesting from #b#p9031001##k. I'll give you a Herb Bag for your accomplishment since I can't give you two of the same bag. How does that sound? \r\n\r\n#b(You can only have one of each bag, Herb Bag or Mineral Bag.)#k",
		accepted = "Good thinking. To make sure you really learned a thing or two about Herbalism, please bring me some materials. I think #b10 #t4022000#s#k, #b10 #t4022001#s#k, #b10 #t4022023#s#k, and #b10000 Mesos#k should do it. That won't take long for you, right?",
		declined = "You will definitely need it, so come see me again when you have time.",
	},
	[7956] = {
		other = 7955,
		bag = 4330004,
		items = { [4020004] = 10, [4010004] = 10, [4011010] = 10 },
		meso = 10000,
		offer = "I see you learned the basics of Mining from #b#p9031002##k. I'll give you a Mineral Bag for your accomplishment since I can't give you two of the same bag. How does that sound?\r\n\r\n#b(You can only have one of each bag, Herb Bag or Mineral Bag.)#k",
		accepted = "Good thinking. To make sure you really learned a thing or two about Mining, please bring me some materials. I think #b10 #t4020004##k, #b10 #t4010004##k, #b10 #t4011010##k and #b10000 mesos#k should do it. That won't take long for you, right?",
		declined = "You will definitely need it, so come see me again when you have time.",
	},
}

-- q7955e / q7956e and Grant's talk
function profession.finishBeginnerBag(npc: Npc, user: User, quest: Quest)
	local bag = beginnerBags[quest.id]
	if bag == nil or quest.state ~= kStarted then
		return
	end
	if user:questState(bag.other) == kCompleted then
		npc:sayOk("You already have a bag from me. I can only give you one of the two, Herb Bag or Mineral Bag.")
		return
	end
	local exchange: { [number]: number } = { [bag.bag] = 1 }
	for item, count in bag.items do
		if not user:hasItem(item, count) then
			npc:sayOk(bag.accepted)
			return
		end
		exchange[item] = -count
	end
	if user.money < bag.meso or not quest:canComplete(npc.id) then
		npc:sayOk(bag.accepted)
		return
	end
	if not user:canExchange(exchange) then
		npc:sayOk("Make some room in your Etc inventory first, then come back to me.")
		return
	end
	if not quest:complete(npc.id) then
		return
	end
	user:exchange(exchange, -bag.meso)
	local other = user:quest(bag.other)
	if other.state == kStarted then
		other:forfeit()
	end
	npc:sayOk(`Well done! Here is your #b#t{bag.bag}##k. Make good use of it!`)
end

local function offerBeginnerBag(npc: Npc, quest: Quest)
	local bag = beginnerBags[quest.id]
	if not npc:askAccept(bag.offer) then
		npc:sayOk(bag.declined)
		return
	end
	if not quest:start(npc.id) then
		npc:sayOk("Hm, you are not ready for this yet.")
		return
	end
	npc:sayOk(bag.accepted)
end

-- Grant's own quests, Quest.wz Say text
local grantTalks: { [number]: QuestTalk } = {
	[3194] = {
		offer = {},
		accepted = {},
		declined = "",
		missing = "",
		finished = {
			"This is the road of the masters. You can learn Herbalism, Mining, Smithing, Accessory Crafting, and Alchemy here.",
			"However, you can only learn 3 Professions. I suggest you visit each master and think carefully before you make your decision.",
		},
	},
	[3199] = {
		offer = { "Ah, so you want to learn about Professions? Of course, of course! I'll tell you whatever you want to know." },
		accepted = { "Very good. Now, let me explain Professions to you..." },
		declined = "But you're the one who came to me?\r\nIf you ever want to craft an item or gather rare materials, come find me. I'll set you on the right path.",
		missing = "",
		finished = {
			"This is #rArdentmill#k, where the masters of all Professions live. Masters of #bHerbalism, Mining, Smithing, Accessory Crafting, and Alchemy#k teach their craft here. Who knows what manner of Profession masters will appear in the future?",
			"Of course, a single person cannot learn all 5 Professions. You can only learn 3. It might be a little restrictive for some people, but rules are rules.",
			"A well rounded Professional knows 2 harvesting skills and 1 crafting skill.\r\n\r\n#rHerbalism + Mining + Alchemy\r\nHerbalism + Mining + Accessory Crafting\r\nHerbalism + Mining + Smithing\r\n#kThose are some good combinations. This way, you can supply yourself with your own crafting materials.",
			"But you should try it for yourself! You'll learn much more quickly that way. Speak to any of the masters in town to learn more about their craft.",
		},
	},
}

local function craftsmanTalk(name: string, kind: string, craft: string, extra: string): QuestTalk
	return {
		offer = {},
		accepted = {},
		declined = "",
		missing = "Not everyone is ready to reach the next stage, oh, no!",
		finished = {
			"Ah, ah! You are here! You are here! Let the lessons begin!",
			`Lv. 10 in {name} is not the end. No, no! It is the beginning! After Lv. 10, there is Craftsman! Beyond that, there is Meister, which no one has yet reached. No one!`,
			"To improve, #ryou must craft things near your level#k. Too high level or too low? No good, no good! Must be near your level.",
			`What is good to craft, you ask? I can see the question in your eyes. {kind}`,
			extra,
			`Tools rust with disuse, so too does your Craftsman skill! #rIf you don't {craft}, you will lose experience over time!#k`,
			"Pour your passion into your craft!",
		},
	}
end

local function meisterTalk(craft: string, extra: string): QuestTalk
	return {
		offer = {},
		accepted = {},
		declined = "",
		missing = "Not everyone is ready to reach the next stage, oh, no!",
		finished = {
			"You are here! I have been waiting! I will tell you the ways of a Meister!",
			`Meisters are more skilled than Craftsman, but the path is not easy. Oh, no! It will require tears and blood! You must craft {craft}`,
			"The difference is, you must craft more. Much more! It will seem endless, but the rewards will be worth it!",
			extra,
			"But just like Craftsmen, Meisters lose skill if they don't craft for a while. Never let that happen!",
			"Next time we speak, I hope you are a Meister.",
		},
	}
end

grantTalks[25949] = craftsmanTalk("Smithing", "Equipment #bLv. 8 or higher#k is good. Equipment #bthat require recipes#k also good.", "smith equipment", "With experience, great Craftsman can make great equipment, with #bbetter chance of getting Bonus Stats#k. Also, #bsome pieces of equipment, only Craftsmen and above can make#k.")
grantTalks[25950] = craftsmanTalk("Accessory Crafting", "Accessories #bLv. 8 or higher#k is good. Accessories #bthat require recipes#k also good.", "craft accessories", "With experience, great Craftsman can craft #bvaluable artifacts#k and #bimprove existing accessories#k!")
grantTalks[25951] = craftsmanTalk("Alchemy", "Crafting Alchemy products #bLv. 8 or higher#k is good, very good!", "practice Alchemy", "With experience, great Craftsman can #bcraft or extract items that have never before been created#k!")
grantTalks[25952] = meisterTalk("#bequipment that is Lv. 8 or above#k! Or #brare items that need recipes#k!", "Meisters can craft #bequipment and items with unheard of stats#k! Better than anyone has ever seen before! Meisters have #bweeded out low-rank Bonus Stats#k, too.")
grantTalks[25953] = meisterTalk("#baccessories that are Lv. 8 or above#k! Or #brare accessories that need recipes#k!", "Meisters can craft #baccessories and items with unheard of stats#k! Better than anyone has ever seen before! Meisters can also #bimprove existing accessories#k.")
grantTalks[25954] = meisterTalk("#bAlchemy products that are Lv. 8 or above#k! Or #brare products that need recipes#k!", "Meisters can #bcraft or extract items with unheard of stats#k!")
grantTalks[25955] = {
	offer = {},
	accepted = {},
	declined = "",
	missing = "Talk to #b#p9031001##k, and she will teach you Herbalism!",
	finished = { "Ooooh! You came! Yes, yes! Talk to #b#p9031001##k, and she will teach you Herbalism!" },
}
grantTalks[25956] = {
	offer = {},
	accepted = {},
	declined = "",
	missing = "Talk to #b#p9031002##k, and he will teach you Mining!",
	finished = { "Ooooh! You came! Yes, yes! Talk to #b#p9031002##k, and he will teach you Mining!" },
}

local grantFinishOrder = { 3194, 25949, 25950, 25951, 25952, 25953, 25954, 25955, 25956 }

-- Grant (9031000): his quests in order, then what Professions are
function profession.grantTalk(npc: Npc, user: User)
	for _, id in grantFinishOrder do
		local quest = user:quest(id)
		if quest.state == kStarted then
			finishWzQuest(npc, quest, grantTalks[id])
			return
		end
	end
	for id in gifts do
		local quest = user:quest(id)
		if quest.state == kStarted or (quest.state == kNotStarted and quest:canStart(npc.id)) then
			profession.grantGift(npc, user, quest)
			return
		end
	end
	for id in beginnerBags do
		local quest = user:quest(id)
		if quest.state == kStarted then
			profession.finishBeginnerBag(npc, user, quest)
			return
		end
	end
	for family, skillId in families do
		local level = user:professionLevel(skillId)
		if level >= 5 and level <= 9 then
			local quest = user:quest(7930 + 5 * (family - 1) + level - 5)
			if quest.state == kStarted then
				profession.finishMasterQuest(npc, user, quest)
				return
			end
			if quest.state == kNotStarted and quest:canStart(npc.id) then
				offerMasterQuest(npc, quest)
				return
			end
		end
	end
	for id, bag in beginnerBags do
		local quest = user:quest(id)
		local other = user:questState(bag.other)
		if quest.state == kNotStarted and other == kNotStarted and quest:canStart(npc.id) then
			offerBeginnerBag(npc, quest)
			return
		end
	end
	local about = user:quest(3199)
	if about.state == kNotStarted and about:canStart(npc.id) then
		local talk = grantTalks[3199]
		if not askPages(npc, talk.offer) then
			npc:sayOk(talk.declined)
			return
		end
		if not about:start(npc.id) then
			return
		end
		npc:sayNext(talk.accepted[1])
		if about:complete(npc.id) then
			sayPages(npc, talk.finished)
		end
		return
	end
	if user.level < 35 then
		npc:sayOk("Greetings! I am Elder Grant of Ardentmill. Come back once you are #bLv. 35#k and have made your #b2nd job advancement#k, and the masters here will teach you a Profession.")
		return
	end
	sayPages(npc, grantTalks[3199].finished)
end

-- The hidden Grant (9031008), the portal on the far right of the lower level
local patches = {
	{ ticket = 4001482, field = 910001003 },
	{ ticket = 4001483, field = 910001004 },
	{ ticket = 4001570, field = 910001007 },
	{ ticket = 4001572, field = 910001009 },
	{ ticket = 4001480, field = 910001005 },
	{ ticket = 4001481, field = 910001006 },
	{ ticket = 4001569, field = 910001008 },
	{ ticket = 4001571, field = 910001010 },
}
-- Etc.img ticket text: "You can enter 3 times a day"
local kPatchEntriesPerDay = 3
-- In no Quest.wz table, holds the patch entries of the day per ticket
local kPatchEntryQuest = 7086

-- The harvesting farms by the higher gathering level
local farms = {
	{ field = 910001011, minLevel = 1 },
	{ field = 910001012, minLevel = 4 },
	{ field = 910001013, minLevel = 7 },
	{ field = 910001014, minLevel = 9 },
}

type Destination = { label: string, go: () -> () }

function profession.gatherMapTalk(npc: Npc, user: User)
	local grant = npc:speaker(npcs.grant)
	local destinations: { Destination } = {}
	local canEnterHerbField = user:questState(3195) == kStarted or user:questState(3196) >= kStarted
	local canEnterMine = user:questState(3197) == kStarted or user:questState(3198) >= kStarted
	if canEnterHerbField then
		table.insert(destinations, {
			label = `#m{profession.field.herbField}#`,
			go = function()
				user:warp(profession.field.herbField)
			end,
		})
	end
	if canEnterMine then
		table.insert(destinations, {
			label = `#m{profession.field.mine}#`,
			go = function()
				user:warp(profession.field.mine)
			end,
		})
	end
	local record = user:quest(kPatchEntryQuest)
	for _, patch in patches do
		if user:hasItem(patch.ticket) then
			table.insert(destinations, {
				label = `#m{patch.field}# (uses 1 #t{patch.ticket}#)`,
				go = function()
					local key = tostring(patch.ticket)
					if dailyUses(record, key) >= kPatchEntriesPerDay then
						grant:sayOk(`You have entered with #b#t{patch.ticket}##k {kPatchEntriesPerDay} times today. Come back tomorrow.`)
						return
					end
					if not user:removeItem(patch.ticket, 1) then
						return
					end
					addDailyUse(record, key)
					user:warp(patch.field)
				end,
			})
		end
	end
	local gatherLevel = math.max(user:professionLevel(skill.herbalism), user:professionLevel(skill.mining))
	for _, farm in farms do
		if gatherLevel >= farm.minLevel then
			table.insert(destinations, {
				label = `#m{farm.field}#`,
				go = function()
					user:warp(farm.field)
				end,
			})
		end
	end
	if #destinations == 0 then
		grant:sayOk(`This path leads to the secret herb patches and mines. You need a ticket from #b#p{npcs.nack}##k to enter, and once you learn Herbalism or Mining, the harvesting farms open to you as well.`)
		return
	end
	local labels = {}
	for _, destination in destinations do
		table.insert(labels, destination.label)
	end
	local choice = grant:askMenu("Where do you want to go?", labels)
	local destination = destinations[choice + 1]
	if destination ~= nil then
		destination.go()
	end
end

-- Dello (2400001): Zero learns its professions and takes Dello's class
local kZeroJobBranch = 101
local kZeroBasics = 41903
local kZeroCrafting = 41904
-- CUIStudyMakingSkill::DoStudy 0x1322BC0 grades the class tiers 0-3
local kClassTiers = { "Basic", "Intermediate", "Advanced", "Expert" }
local kClassesPerDay = 3
-- In no Quest.wz table, holds Dello's classes of the day
local kClassQuest = 7085
local kClassKey = "classes"
local kMaxFatigue = 200
-- Dello's class raises a profession below this level
local kClassMaxLevel = 10

function profession.isZero(user: User): boolean
	return user.job // 100 == kZeroJobBranch
end

-- q41903s and Dello's talk: Herbalism and Mining together
function profession.zeroBasics(npc: Npc, user: User, quest: Quest)
	if quest.state == kCompleted then
		return
	end
	npc:sayNext("Zero, there are many professions in Maple World. #bHerbalism#k and #bMining#k are the two that every crafter starts with.")
	if not npc:askAccept("Herbalism lets you gather herbs, and Mining lets you dig up ore. They're not so hard to master. Shall I teach you both?") then
		npc:sayOk("Let me know when you want to learn. I'll be right here.")
		return
	end
	for _, skillId in { skill.herbalism, skill.mining } do
		if user:professionLevel(skillId) == 0 then
			local refusal = user:learnProfession(skillId)
			if refusal ~= nil then
				npc:sayOk(refusal)
				return
			end
		end
	end
	if quest.state == kNotStarted and not quest:start(npc.id) then
		return
	end
	quest:complete(npc.id)
	npc:sayOk("There! You know #bHerbalism#k and #bMining#k now. Approach herbs and veins and press the Space bar to gather them. A little more work, and they might lead to something great.")
end

local crafts = { skill.smithing, skill.accessory, skill.alchemy }

-- False when the player declined, so Dello's menu still opens
local function zeroCraftingTalk(npc: Npc, user: User, quest: Quest): boolean
	for _, known in crafts do
		if user:professionLevel(known) > 0 then
			if quest.state == kNotStarted and not quest:start(npc.id) then
				return false
			end
			if not quest:complete(npc.id) then
				return false
			end
			npc:sayOk(`You already know #b{infos[known].name}#k, so there is nothing more to learn from me there. Come to my class when you want to raise your Mastery.`)
			return true
		end
	end
	if quest.state == kNotStarted then
		if not npc:askAccept("Zero, did you know that there are many professions in Maple World? Herbalism and Mining are two key professions that go with crafting.\r\nHow about taking up a crafting #bprofession#k?") then
			return false
		end
		quest:start(npc.id)
	end
	npc:sayNext("#bSmithing#k is for crafting equipment, #bAccessory Crafting#k is for crafting accessories, and #bAlchemy#k is for concocting potions.\r\nYour #rFatigue Points#k AND #rMastery#k will both increase when you craft something.")
	npc:sayNext("If you #btake my class#k, you can raise the #rMastery#k level of a Profession.\r\nYou can also accumulate Mastery through #bProduction#k. Production can be done #rin front of the Ardentmill's production tools#k or #rnear the Cabinet#k inside the temple.")
	local choice = npc:askMenu("Which profession would you like to learn?", {
		infos[skill.smithing].name,
		infos[skill.accessory].name,
		infos[skill.alchemy].name,
	})
	local craft = crafts[choice + 1]
	if craft == nil then
		return true
	end
	local refusal = user:learnProfession(craft)
	if refusal ~= nil then
		npc:sayOk(refusal)
		return true
	end
	quest:complete(npc.id)
	npc:sayOk(`You learned #b{infos[craft].name}#k! You can always forget it later with the masters in Ardentmill.`)
	return true
end

-- Dello's Midway Check quests, by family
type Midway = { skill: number, item: number, count: number, level: number, exp: number, meso: number, coins: number }

local kTimeCoin = 4310085
local midways: { [number]: Midway } = {
	[41913] = { skill = skill.herbalism, item = 4023004, count = 1, level = 3, exp = 300000, meso = 1000, coins = 3 },
	[41914] = { skill = skill.herbalism, item = 4023008, count = 1, level = 5, exp = 500000, meso = 3000, coins = 5 },
	[41915] = { skill = skill.herbalism, item = 4023013, count = 1, level = 7, exp = 700000, meso = 5000, coins = 7 },
	[41916] = { skill = skill.mining, item = 4011001, count = 1, level = 3, exp = 300000, meso = 1000, coins = 3 },
	[41917] = { skill = skill.mining, item = 4005002, count = 1, level = 5, exp = 500000, meso = 3000, coins = 5 },
	[41918] = { skill = skill.mining, item = 4021002, count = 1, level = 7, exp = 700000, meso = 5000, coins = 7 },
	[41919] = { skill = skill.smithing, item = 1002338, count = 1, level = 5, exp = 500000, meso = 50000, coins = 5 },
	[41920] = { skill = skill.smithing, item = 1002379, count = 1, level = 7, exp = 700000, meso = 100000, coins = 7 },
	[41921] = { skill = skill.accessory, item = 1012209, count = 1, level = 5, exp = 500000, meso = 100000, coins = 5 },
	[41922] = { skill = skill.accessory, item = 1012211, count = 1, level = 7, exp = 700000, meso = 200000, coins = 7 },
	[41923] = { skill = skill.alchemy, item = 2003004, count = 50, level = 5, exp = 500000, meso = 100000, coins = 5 },
	[41924] = { skill = skill.alchemy, item = 2003006, count = 50, level = 7, exp = 700000, meso = 200000, coins = 7 },
}

local function midwayOffer(midway: Midway): { offer: string, accepted: string, declined: string }
	local item = midway.item
	if midway.skill == skill.herbalism or midway.skill == skill.mining then
		local name = infos[midway.skill].name
		local wanted = if midway.skill == skill.herbalism then "some #roil#k" else "#rsomething#k"
		return {
			offer = `Hello Zero, how's your {name} coming along?\r\nI actually need something right away... Can you get me {wanted}? You can craft it using your #b{name}#k Profession.`,
			accepted = `I knew I could count on you, Zero!\r\nI need #b#i{item}##t{item}##k for my research. You can make it if your #b{name}#k is at #rlevel {midway.level}#k.\r\nOr you can buy one if you're feeling a bit lazy. Either way, please bring me #b1 #i{item}##t{item}##k.`,
			declined = "It shouldn't be too hard to make. Let me know if you can spare the time...",
		}
	elseif midway.skill == skill.smithing then
		return {
			offer = "Hello Zero, how's your Smithing coming along?\r\nIt seems like you're pretty proficient at #bSmithing#k now, so could you make me a #rhelmet#k? I want a new look.",
			accepted = `Ohh, you're willing to make it yourself!\r\nI always wanted to try on a #b#i{item}##t{item}##k from Maple World! You can make it if your #bSmithing level#k is at #r{midway.level}#k.\r\nOf course, you can just buy #b1 #i{item}##t{item}##k if you're feeling a bit lazy.`,
			declined = "Oh, you have stuff to do? Let me know if you can spare some time!",
		}
	elseif midway.skill == skill.accessory then
		return {
			offer = "Hi Zero, how's Accessory Crafting coming along?\r\nI bet you're pretty good at #bAccessory Crafting#k by now, so can you make me a #rFace Accessory#k?",
			accepted = `Really? Then can you get me #b1 #i{item}##t{item}##k? I bet it'll make me a lot braver! I'm counting on you, Zero.`,
			declined = "Aww, I really wanted to check one out...",
		}
	end
	return {
		offer = "Hello Zero, how are your Alchemy studies coming along?\r\nI think you're pretty knowledgeable about #bAlchemy#k by now, so can you make me a #rpotion#k? I-it's not just for me to taste! I-it's for my r-research!",
		accepted = `I-I'm so touched...\r\nI saw #b#i{item}##t{item}##k in my encyclopedia. Can you get me #r{midway.count}#k of them?`,
		declined = "Okay. I-I'm not disappointed. But do come back when you change your mind!",
	}
end

-- q41913e-q41924e and Dello's talk: take the item, give the rewardSummary
function profession.finishMidway(npc: Npc, user: User, quest: Quest)
	local midway = midways[quest.id]
	if midway == nil or quest.state ~= kStarted then
		return
	end
	if not user:hasItem(midway.item, midway.count) or not quest:canComplete(npc.id) then
		npc:sayOk(`I don't think you have #b{midway.count} #t{midway.item}##k yet.`)
		return
	end
	local exchange = { [midway.item] = -midway.count, [kTimeCoin] = midway.coins }
	if not user:canExchange(exchange) then
		npc:sayOk("Your inventory is full. Make some room, and I'll give you your reward.")
		return
	end
	if not quest:complete(npc.id) then
		return
	end
	user:exchange(exchange, midway.meso)
	user:gainExp(midway.exp)
	npc:sayOk(`This is just what I wanted! Thank you, Zero. Here is a little something for your trouble.`)
end

local function offerMidway(npc: Npc, quest: Quest)
	local talk = midwayOffer(midways[quest.id])
	if not npc:askAccept(talk.offer) then
		npc:sayOk(talk.declined)
		return
	end
	if not quest:start(npc.id) then
		return
	end
	npc:sayOk(talk.accepted)
end

local function classTalk(npc: Npc, user: User)
	local record = user:quest(kClassQuest)
	if dailyUses(record, kClassKey) >= kClassesPerDay then
		npc:sayOk(`That's all the classes I can give in one day, Zero. Come back tomorrow!`)
		return
	end
	local known: { number } = {}
	local labels: { string } = {}
	for _, skillId in families do
		local level = user:professionLevel(skillId)
		if level > 0 and level < kClassMaxLevel then
			table.insert(known, skillId)
			table.insert(labels, `{infos[skillId].name} (Lv. {level})`)
		end
	end
	if #known == 0 then
		npc:sayOk("My class can raise the mastery of a profession below Lv. 10. Learn a profession first, Zero!")
		return
	end
	local skillId = known[npc:askMenu("Which profession do you want to study?", labels) + 1]
	if skillId == nil then
		return
	end
	local level = user:professionLevel(skillId)
	local max = user:professionMaxProficiency(skillId)
	if user:professionProficiency(skillId) >= max then
		npc:sayOk(`Your {infos[skillId].name} mastery is already full. Level it up with #b#p{infos[skillId].master}##k in Ardentmill first.`)
		return
	end
	local tiers: { string } = {}
	for tier = 1, math.min(level, #kClassTiers) do
		table.insert(tiers, `{kClassTiers[tier]} class`)
	end
	local tier = npc:askMenu(`Which class do you want to take? A harder class teaches more, but it tires you more too.\r\nFatigue: #b{user.fatigue} / {kMaxFatigue}#k`, tiers)
	if tier < 0 or tier >= #tiers then
		return
	end
	if not user:mirrorStudy(skillId, tier) then
		npc:sayOk("You look too tired for this class, Zero. Get some rest and come back.")
		return
	end
	addDailyUse(record, kClassKey)
end

local function learnAtDello(npc: Npc, user: User)
	local unknown: { number } = {}
	local labels: { string } = {}
	for _, skillId in families do
		if user:professionLevel(skillId) == 0 then
			table.insert(unknown, skillId)
			table.insert(labels, infos[skillId].name)
		end
	end
	if #unknown == 0 then
		npc:sayOk("You already know every profession I can teach.")
		return
	end
	local skillId = unknown[npc:askMenu("Which profession do you want to learn? You can learn 3: Herbalism, Mining and one crafting profession.", labels) + 1]
	if skillId == nil then
		return
	end
	local refusal = user:learnProfession(skillId)
	if refusal ~= nil then
		npc:sayOk(refusal)
		return
	end
	npc:sayOk(`You learned #b{infos[skillId].name}#k!`)
end

-- Dello's talk for Zero, false for anyone else
function profession.delloTalk(npc: Npc, user: User): boolean
	if not profession.isZero(user) then
		return false
	end
	local basics = user:quest(kZeroBasics)
	if basics.state ~= kCompleted and basics:canStart(npc.id) then
		profession.zeroBasics(npc, user, basics)
		return true
	end
	local crafting = user:quest(kZeroCrafting)
	local craftingOpen = crafting.state == kStarted or (crafting.state == kNotStarted and crafting:canStart(npc.id))
	if craftingOpen and zeroCraftingTalk(npc, user, crafting) then
		return true
	end
	for id in midways do
		local quest = user:quest(id)
		if quest.state == kStarted then
			profession.finishMidway(npc, user, quest)
			return true
		end
	end
	for id in midways do
		local quest = user:quest(id)
		if quest.state == kNotStarted and quest:canStart(npc.id) then
			offerMidway(npc, quest)
			return true
		end
	end
	local choice = npc:askMenu("Healthy mind leads to a healthy body! What would you like, Zero?", {
		"Take your class.",
		"Learn a profession.",
	})
	if choice == 0 then
		classTalk(npc, user)
	elseif choice == 1 then
		learnAtDello(npc, user)
	end
	return true
end

return profession
