--!strict
-- The Beast Tamer's cure (59262-59268), its scenes, and the Temple of Time step 59183
local direction = require("lib/direction")
local ossyria = require("lib/beast_tamer_ossyria")
local templeOfTime = require("lib/temple_of_time")

local cure = {}

cure.quest = {
	searchingWillpower = 59262,
	trueCure = 59268,
	ellinGuardian = 31232,
	whereYouCameFrom = 59183,
}

cure.npc = {
	neinheart = 1101002,
	cygnus = 1101000,
	sceneNeinheart = 9390388,
	sceneCygnus = 1105000,
	sceneEvan = 9390391,
	sceneFort = 9390382,
	memoryKeeper = 2140001,
}

cure.item = {
	emptyBottle = 4034044,
	fullBottle = 4034055,
}

-- The willpower quests 59263-59267: the hero's line at the end and the willpower the act gives
cure.willpower = {
	[59263] = { item = 4034045, line = "Help the people of the future? Take my willpower, and let it fight for them as I fight for this forest." },
	[59264] = { item = 4034046, line = "My will is to protect what I love. If it can heal those people, let it go with you." },
	[59265] = { item = 4034047, line = "Stubborn, aren't you? Good. Stubbornness is half of willpower. Take mine." },
	[59266] = { item = 4034048, line = "A bottle that holds courage? Ha! Fill it to the brim, then." },
	[59267] = { item = 4034049, line = "If a mother's hope can wake them, take it. I have more than enough to spare." },
}

cure.order = { 59263, 59264, 59265, 59266, 59267 }

cure.field = {
	ereve = 130000000,
	altaireCamp = 300000000,
	ellinScene = 866010676,
	bottleScene = 866010677,
	ceremonyScene = 866010678,
}

local kRoom = "Make some room in your inventory first."

local function playScene(user: User, lines: { direction.Line })
	direction.begin(user, { lock = false })
	direction.talk(user, lines)
	direction.finish(user)
end

local function hasBottleRoom(user: User): boolean
	return user:hasItem(cure.item.emptyBottle) or user:canHold(cure.item.emptyBottle)
end

-- q59262s at Neinheart: the empty bottle, then off to the Ellin Forest
function cure.searchStart(npc: Npc, user: User, quest: Quest)
	if quest.state == ossyria.kNotStarted then
		npc:sayNext("You brought the captives home, but look at them. They're alive, yet they stare into nothing. Arkarium's experiments drained their spirit.")
		npc:sayNext("Medicine will not fix this. They need willpower, and the strongest willpower belongs to heroes.")
		if not npc:askAccept("In the Ellin Forest of the distant past, heroes like #bAthena Pierce#k still walk. Will you fill this #b#t4034044##k with the willpower of five of them?") then
			npc:sayOk("Think it over. Those people cannot wait forever.")
			return
		end
		if not hasBottleRoom(user) then
			npc:sayOk("Make room in your #bEtc#k inventory for the bottle first.")
			return
		end
		if not quest:start() then
			npc:sayOk("Come back when you're ready.")
			return
		end
	elseif quest.state ~= ossyria.kStarted then
		return
	end
	if not user:hasItem(cure.item.emptyBottle) and not user:gainItem(cure.item.emptyBottle) then
		npc:sayOk("Make room in your #bEtc#k inventory for the bottle, then talk to me again.")
		return
	end
	if user:questState(cure.quest.ellinGuardian) ~= ossyria.kCompleted then
		npc:sayOk("The heroes of Ellin Forest will only trust a #bEllin Forest Guardian#k. From level 95, #bSpiegelmann's Invitation#k leads you to the forest. Earn the title, then gather their willpower.")
		return
	end
	npc:sayOk("You are already known in that forest, I hear. Then go. Kanderune, Athena Pierce, Perzen, Lohd and Yuris: ask each of them.")
	user:warp(cure.field.ellinScene)
end

-- The selfStart of a willpower quest: the player's own line, then the start
function cure.willpowerStart(npc: Npc, user: User, quest: Quest)
	if quest.state ~= ossyria.kNotStarted then
		return
	end
	if not quest:start() then
		return
	end
	npc:sayOk(`(#b{quest.name}#k: I should ask for it in the Ellin Forest, once the forest trusts me.)`, { playerSpeaks = true })
end

-- The hero's end of a willpower quest: the act gives the willpower
function cure.willpowerEnd(npc: Npc, user: User, quest: Quest)
	local row = cure.willpower[quest.id]
	if quest.state ~= ossyria.kStarted or row == nil then
		return
	end
	npc:sayNext(row.line)
	if not quest:complete() then
		npc:sayOk(kRoom)
		return
	end
	npc:sayOk(`(You put #b#t{row.item}##k into the #b#t{cure.item.emptyBottle}##k.)`, { playerSpeaks = true })
end

-- q59262e (selfComplete): the five willpowers fill the bottle
function cure.searchEnd(npc: Npc, user: User, quest: Quest)
	if quest.state ~= ossyria.kStarted then
		return
	end
	for _, id in cure.order do
		local row = cure.willpower[id]
		if not user:hasItem(row.item) then
			npc:sayOk(`(The bottle is still missing #b#t{row.item}##k.)`, { playerSpeaks = true })
			return
		end
	end
	local exchange: { [number]: number } = { [cure.item.fullBottle] = 1 }
	for _, id in cure.order do
		exchange[cure.willpower[id].item] = -1
	end
	if user:hasItem(cure.item.emptyBottle) then
		exchange[cure.item.emptyBottle] = -1
	end
	if not user:canExchange(exchange) then
		npc:sayOk(kRoom, { playerSpeaks = true })
		return
	end
	npc:sayNext("(The five willpowers swirl together inside the bottle. It grows warm in your hands.)", { playerSpeaks = true })
	npc:sayOk("(Bring the #b#t4034055##k back to Neinheart in Ereve.)", { playerSpeaks = true })
	if not quest:complete() or not user:exchange(exchange) then
		return
	end
	user:warp(cure.field.bottleScene)
end

-- q59268e at Cygnus: the ceremony scene, then home in Ereve
function cure.trueCureEnd(npc: Npc, user: User, quest: Quest)
	if quest.state ~= ossyria.kStarted then
		return
	end
	npc:sayNext("So this is the willpower of the heroes of the past. I can feel it from here.")
	npc:sayOk("Let us not make those poor people wait a moment longer. Come with me.")
	if not quest:complete() then
		npc:sayOk(kRoom)
		return
	end
	user:warp(cure.field.ceremonyScene)
end

-- q59183s at Bluffing Tom: the Beast Tamer's Temple of Time memory, after the Kaiser's q25808s
function cure.whereYouCameFrom(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Hey, it's you! The big hero, back in little old Stump Town! Did I ever tell you about the time I saw a Kobold THIS big? Pshaw, of course I did.")
	npc:sayNextPrev("#b(The same old Bluffing Tom. Arboren, the Kobolds, Fort, Lai, Eka and Arby... This is where everything started.)#k", { playerSpeaks = true })
	if quest.state == ossyria.kNotStarted and not quest:start() then
		return
	end
	if user:questState(quest.id) == ossyria.kStarted and not quest:complete() then
		return
	end
	templeOfTime.restoreMemory(user)
	npc:sayOk(`#b(Your memories are back. Return to the #p{cure.npc.memoryKeeper}#.)#k`, { playerSpeaks = true })
end

local scenes: { [string]: { direction.Line } } = {
	ellin = {
		{ speaker = cure.npc.neinheart, text = "The Ellin Forest lies in the distant past, beyond the Gate of Time. Its heroes will remember a Guardian." },
		{ player = true, text = "(Fort, Lai, Eka and Arby crowd around the empty bottle, curious.)" },
		{ speaker = cure.npc.neinheart, text = "Fill that bottle, and hurry back." },
	},
	bottle = {
		{ player = true, text = "(The willpower in the bottle resonates. Faint lights rise from it and drift around the room.)" },
		{ speaker = cure.npc.sceneNeinheart, text = "Remarkable. I have never seen anything like it." },
		{ speaker = cure.npc.sceneNeinheart, text = "Take it to the Empress at once. She will know what to do." },
	},
	ceremony = {
		{ speaker = cure.npc.sceneCygnus, text = "Heroes of the past, lend these people your will." },
		{ player = true, text = "(Light pours from the bottle over the rescued captives. One by one, they blink, as if waking from a long dream.)" },
		{ speaker = cure.npc.sceneEvan, text = "Look! They're waking up!" },
		{ speaker = cure.npc.sceneFort, text = "Hmph. Not bad, kid. Not bad at all." },
		{ speaker = cure.npc.sceneCygnus, text = "Thank you, Beast Tamer. Arboren, and all of Maple World, owe you a great debt." },
	},
}

-- onUserEnter_866010676: Neinheart sends the player to the Ellin Forest
function cure.ellinScene(user: User)
	if user:questState(cure.quest.searchingWillpower) == ossyria.kStarted then
		playScene(user, scenes.ellin)
	end
	user:warp(cure.field.altaireCamp)
end

-- onUserEnter_866010677: the bottle filled
function cure.bottleScene(user: User)
	if user:questState(cure.quest.searchingWillpower) == ossyria.kCompleted and user:questState(cure.quest.trueCure) == ossyria.kNotStarted then
		playScene(user, scenes.bottle)
	end
	user:warp(cure.field.ereve)
end

-- onUserEnter_866010678: the cure at Cygnus, the end of the live line
function cure.ceremonyScene(user: User)
	if user:questState(cure.quest.trueCure) == ossyria.kCompleted then
		playScene(user, scenes.ceremony)
	end
	user:warp(cure.field.ereve)
end

return cure
