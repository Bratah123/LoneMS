--!strict
-- Beast Tamer mode unlocks 59030 / 59031, medal quests 59326-59333, system quests
local beastTamer = require("lib/beast_tamer")

local medal = {}

local kNotStarted = beastTamer.kNotStarted
local kStarted = beastTamer.kStarted
local kCompleted = beastTamer.kCompleted

local equipRoom = "Clear a slot in your #bEquip#k inventory first. Your medal goes there."

-- Held, worn, or shown done by its medal quest: such a medal is never given again
function medal.hasHad(user: User, item: number, medalQuest: number): boolean
	return user:hasItem(item) or user:isWearing(item) or user:questState(medalQuest) == kCompleted
end

-- True when the medal fits or is not due. Otherwise tells the player
function medal.roomFor(speaker: Npc, user: User, item: number, medalQuest: number): boolean
	if medal.hasHad(user, item, medalQuest) or user:canHold(item) then
		return true
	end
	speaker:sayOk(equipRoom)
	return false
end

function medal.give(user: User, item: number, medalQuest: number)
	if not medal.hasHad(user, item, medalQuest) then
		user:gainItem(item)
	end
end

type Unlock = {
	skill: number,
	item: number,
	medalQuest: number,
	speaker: number,
	lines: { string },
}

-- The end NPCs Eka / Arby stand only in tutorial fields, so the start completes
local unlocks: { [number]: Unlock } = {
	[beastTamer.quest.ekaPower] = {
		skill = beastTamer.mode.hawk,
		item = beastTamer.medal.treeFairy,
		medalQuest = beastTamer.quest.tamingTheBeast,
		speaker = beastTamer.npc.eka,
		lines = {
			"Hmph. Level 30 already? I suppose you're not completely hopeless.",
			"Fine. I'll share my power with you, but don't you dare embarrass me.",
			"Press #bShift#k and choose #bHawk Mode#k. Try not to fly into a tree.",
		},
	},
	[beastTamer.quest.summoningArby] = {
		skill = beastTamer.mode.cat,
		item = beastTamer.medal.forestProtector,
		medalQuest = beastTamer.quest.unleashingTheBeast,
		speaker = beastTamer.npc.arby,
		lines = {
			"Level 50! Look at you, all grown up. My turn to pitch in!",
			"My power keeps your friends going. Healing, cheering, that kind of thing.",
			"Press #bShift#k and choose #bCat Mode#k. Meow!",
		},
	},
}

-- q59030s / q59031s: the whole step, from the talk to the complete
function medal.modeUnlock(speaker: Npc, user: User, q: Quest)
	local rule = unlocks[q.id]
	if rule == nil or q.state == kCompleted then
		return
	end
	if q.state == kNotStarted and not q:canStart() then
		return
	end
	local voice = speaker:speaker(rule.speaker)
	if not medal.roomFor(voice, user, rule.item, rule.medalQuest) then
		return
	end
	for index, line in rule.lines do
		if index < #rule.lines then
			voice:sayNext(line)
		else
			voice:sayOk(line)
		end
	end
	if q.state == kNotStarted and not q:start() then
		return
	end
	beastTamer.teachMode(user, rule.skill)
	medal.give(user, rule.item, rule.medalQuest)
	q:forceComplete()
end

-- q59326s-q59329s: autoAccept display quests that start while the medal is held
function medal.display(user: User, q: Quest)
	if q.state == kNotStarted and not q:start() then
		return
	end
	if q.state == kStarted then
		q:complete()
	end
end

type Channeling = { item: number, speaker: number }

-- The medal and the critter of each 59330-59333, which QuestEx 59334 starts
local channeling: { [number]: Channeling } = {
	[beastTamer.quest.channelingFort] = { item = beastTamer.medal.channelingFort, speaker = beastTamer.npc.fort },
	[beastTamer.quest.channelingLai] = { item = beastTamer.medal.channelingLai, speaker = beastTamer.npc.lai },
	[beastTamer.quest.channelingEka] = { item = beastTamer.medal.channelingEka, speaker = beastTamer.npc.eka },
	[beastTamer.quest.channelingArby] = { item = beastTamer.medal.channelingArby, speaker = beastTamer.npc.arby },
}

-- q59330s-q59333s: the medal, then the complete
function medal.channeling(speaker: Npc, user: User, q: Quest)
	local rule = channeling[q.id]
	if rule == nil or q.state == kCompleted then
		return
	end
	local item = rule.item
	if not medal.roomFor(speaker:speaker(rule.speaker), user, item, q.id) then
		return
	end
	if q.state == kNotStarted and not q:start() then
		return
	end
	medal.give(user, item, q.id)
	if q:complete() then
		user:message(`{q.name} complete! A new medal is in your Equip inventory.`)
	end
end

-- q59320s / q59322s: Guardian's Blessings, the coins of levels 10 to 150
function medal.blessings(speaker: Npc, user: User, q: Quest)
	if q.state ~= kNotStarted then
		return
	end
	local voice = speaker:speaker(beastTamer.npc.arby)
	voice:sayNext("Psst! Every time you gain a level between #b10#k and #b150#k, the Guardians send you a blessing.")
	voice:sayOk("When the quest bulb blinks, open it and pick up your gift!")
	q:start()
end

-- q59401s Arby's Pet Tutorial
function medal.petTutorial(speaker: Npc, user: User, q: Quest)
	if q.state ~= kNotStarted then
		return
	end
	local voice = speaker:speaker(beastTamer.npc.arby)
	voice:sayNext("Pets are a lot like the Critter Champs. Well, less fluffy. Okay, sometimes just as fluffy.")
	voice:sayOk("Keep your pet fed and it will pick up loot for you. Come find me and I'll tell you more!")
	q:start()
end

return medal
