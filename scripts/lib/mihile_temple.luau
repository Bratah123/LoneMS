--!strict
-- The Mihile Temple of Time story 20751-20758 and 3559
local mihile = require("lib/mihile")
local templeOfTime = require("lib/temple_of_time")

local temple = {}

temple.quest = {
	toTheTemple = 20751,
	dimensionalSchism = 20752,
	arkariumsBarrier = 20753,
	lambentEssence = 20754,
	infiltrate = 20755,
	judgment = 20756,
	arkariumsEnd = 20757,
	stainedSoul = 20758,
	-- QR 20760 is 20758's start demand: "0" offers it, "1" once Noble Mind is maxed
	nobleMindRecord = 20760,
	whereYouCameFrom = 3559,
}

-- Quest.wz Check.img infoex values the end demands read
temple.record = {
	found = "find",
	barrierBroken = "Complete",
	soulsOpen = "0",
	soulsDone = "1",
}

temple.item = {
	lightCatcher = 2270023,
	saturatedLightCatcher = 4033116,
	stainedSoul = 4033117,
	lambentEssence = 2430564,
}

-- 20754 starts with 20 Light Catchers and ends at 20 Saturated Light Catchers
temple.catchCount = 20

temple.field = {
	threeDoors = 270000000,
	hallowedGround = 913060000,
	corridor = 927010000,
	dimensionalSchism = 272030000,
	pathOfDarkness1 = 272030100,
	pathOfDarkness2 = 272030200,
	foyer = 272030300,
	altar = 272030400,
	prison = 272030410,
}

temple.npc = {
	della = 1103006,
	statue = 1104209,
}

temple.mob = {
	corruptedGuard = 9300301,
}

-- Skill.wz 5000.img 50000202 common/maxLevel
temple.nobleMind = { skill = 50000202, maxLevel = 6 }

temple.event = "mihile_dark_temple"

-- game::field::kSharedInstance, the instance id of a field nobody owns
temple.kSharedInstance = 0

local refusal = "You cannot do that right now. Come back to me later."

local function canOffer(quest: Quest, npcId: number): boolean
	return quest.state ~= mihile.kStarted and quest:canStart(npcId)
end

-- Starts a quest the client may have auto started already
local function ensureStarted(quest: Quest, npcId: number): boolean
	return quest.state == mihile.kStarted or quest:start(npcId)
end

-- Stained Soul (20758), q20758e and Neinheart: one Noble Mind level per soul, never the act's 10000202
function temple.offerStainedSoul(npc: Npc, user: User, quest: Quest)
	if quest.state ~= mihile.kStarted then
		npc:sayOk("Arkarium's corruption lingers in the Dimensional Schism. Bring me a Stained Soul when you can.")
		return
	end
	if not user:hasItem(temple.item.stainedSoul) then
		npc:sayOk("Not yet? Please try harder. Just one Stained Soul is all I need.")
		return
	end
	npc:sayNext("The corruption of this soul bears some investigation. Perhaps it will be the key to undoing the Black Mage, though I doubt it would be so easy. Regardless, I will teach you a skill in return. I call it, #bNoble Mind#k.")
	if quest.state ~= mihile.kStarted or not user:hasItem(temple.item.stainedSoul) then
		return
	end
	local level = math.min(user:skillLevel(temple.nobleMind.skill) + 1, temple.nobleMind.maxLevel)
	if not user:teachSkill(temple.nobleMind.skill, level, level) then
		npc:sayOk(refusal)
		return
	end
	user:removeItem(temple.item.stainedSoul, 1)
	quest:completeWithoutAct()
	if level >= temple.nobleMind.maxLevel then
		user:quest(temple.quest.nobleMindRecord):setRecord(temple.record.soulsDone)
		npc:sayOk("Your Noble Mind has reached its peak. There is nothing more these souls can teach you.")
		return
	end
	npc:sayOk("You may bring me more Stained Souls, though my research will take a day to complete for each one. I will continue to advance your Noble Mind skill further with each soul you bring.")
end

-- Where You Came From (3559), q3559s and Neinheart: the memory 3507's end demand reads
function temple.whereYouCameFrom(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Where we first met? That would be Limbert's General Store. You were a nameless young helper sweeping the floor, and quite insignificant back then.")
	if quest.state == mihile.kNotStarted and not quest:start(npc.id) then
		npc:sayOk(refusal)
		return
	end
	if quest.state == mihile.kStarted and not quest:complete(npc.id) then
		npc:sayOk(refusal)
		return
	end
	templeOfTime.restoreMemory(user)
	npc:sayOk("And now look at you, the Knight of Light. Go back to the #bMemory Keeper#k in the Temple of Time.")
end

-- Lambent Essence (20754): the Light Catchers, topped up when some were lost
local function lambentEssence(npc: Npc, user: User): boolean
	local quest = user:quest(temple.quest.lambentEssence)
	if quest.state == mihile.kStarted then
		if quest:canComplete(mihile.npc.shinsoo) then
			npc:sayOk(`Take the Saturated Light Catchers to #b#p{mihile.npc.shinsoo}##k.`)
			return true
		end
		local held = user:itemCount(temple.item.lightCatcher) + user:itemCount(temple.item.saturatedLightCatcher)
		if held < temple.catchCount then
			if not user:gainItem(temple.item.lightCatcher, temple.catchCount - held) then
				npc:sayOk("Make room in your Use inventory for the Light Catchers.")
				return true
			end
		end
		npc:sayOk("Use the Light Catcher I gave you and go through the portal at the bottom right of Shinsoo's wings to access the Hallowed Ground. Weaken the spirits to under 30% of their lifeforce, then use the Light Catcher to capture them. After that, speak with Shinsoo.")
		return true
	end
	if not canOffer(quest, npc.id) then
		return false
	end
	npc:sayNext("You've returned from the Temple of Time. Did you meet Della?")
	npc:sayNextPrev("Della's curiosity may have saved us all if she's correct about Arkarium hiding in the Dimensional Schism. Did she have a plan?")
	if not npc:askAccept("The Lambent Essence? I suppose that might work. You'll need a Light Catcher to gain enough power to create it.") then
		npc:sayOk("There is no shortcut to victory. You'll just have to listen to what I have to say.")
		return true
	end
	if not user:canHold(temple.item.lightCatcher, temple.catchCount) then
		npc:sayOk("Make room in your Use inventory for the Light Catchers.")
		return true
	end
	if not canOffer(quest, npc.id) or not quest:start(npc.id) then
		npc:sayOk(refusal)
		return true
	end
	npc:sayOk("Use the Light Catcher I gave you and go through the portal at the bottom right of Shinsoo's wings to access the Hallowed Ground. You will find spirits there that we can use in creating the Lambent Essence. Weaken them to under 30% of their lifeforce, then use the Light Catcher to capture them. After that, speak with Shinsoo.")
	return true
end

-- QR 20760 is written by no act: "0" once Arkarium falls, so 20758 can be offered
local function openStainedSouls(user: User)
	if user:questState(temple.quest.arkariumsEnd) ~= mihile.kCompleted then
		return
	end
	local record = user:quest(temple.quest.nobleMindRecord)
	if record.record == "" then
		record:setRecord(temple.record.soulsOpen)
	end
end

local function stainedSoul(npc: Npc, user: User): boolean
	openStainedSouls(user)
	local quest = user:quest(temple.quest.stainedSoul)
	if quest.state == mihile.kStarted then
		temple.offerStainedSoul(npc, user, quest)
		return true
	end
	if not canOffer(quest, npc.id) then
		return false
	end
	if not npc:askAccept("I am honestly impressed by your accomplishment. Arkarium was a fearsome adversary. I hope you'll understand that your work is not done. Are you ready for your next mission?") then
		npc:sayOk("Do you have other things to take care first?")
		return true
	end
	if not canOffer(quest, npc.id) or not quest:start(npc.id) then
		npc:sayOk(refusal)
		return true
	end
	npc:sayNext("Arkarium's corruption lingers in the area. Return to the Dimensional Schism and bring me a Stained Soul.")
	npc:sayOk("The only way to obtain one of these souls is by defeating Arkarium. Withhold your outrage, Arkarium exists outside of time now. He will still be there when you return.")
	return true
end

local function neinheart(npc: Npc, user: User): boolean
	local toTheTemple = user:quest(temple.quest.toTheTemple)
	if toTheTemple.state == mihile.kStarted then
		npc:sayOk(`#p{temple.npc.della}# will await your arrival at the #m270000100#. Please find out if she has anything new to tell us.`)
		return true
	end
	if canOffer(toTheTemple, npc.id) then
		if not npc:askAccept(`I have need of you again. Go to the Temple of Time and meet #bInformant #p{temple.npc.della}##k. She is collecting intelligence on the Black Mage and could use an assistant.`) then
			npc:sayOk("Go ahead and finish your business here. The mission can wait.")
			return true
		end
		if not ensureStarted(toTheTemple, npc.id) then
			npc:sayOk(refusal)
			return true
		end
		npc:sayOk(`#p{temple.npc.della}# is in need of some help. You'll hurry, I presume?`)
		return true
	end
	if lambentEssence(npc, user) or stainedSoul(npc, user) then
		return true
	end
	local memory = user:quest(temple.quest.whereYouCameFrom)
	if canOffer(memory, npc.id) then
		temple.whereYouCameFrom(npc, user, memory)
		return true
	end
	return false
end

-- Lambent Essence (20754) ends at Shinsoo by its act: -20 Saturated Light Catchers, +1 essence
local function shinsoo(npc: Npc, user: User): boolean
	local quest = user:quest(temple.quest.lambentEssence)
	if quest.state ~= mihile.kStarted then
		return false
	end
	if not quest:canComplete(npc.id) then
		npc:sayOk("The Light Catcher must be full of spirits to create the Lambent Essence.")
		return true
	end
	if not quest:complete(npc.id) then
		npc:sayOk("Make room in your Use inventory for the Lambent Essence.")
		return true
	end
	npc:sayOk(`The spirits have become the #b#t{temple.item.lambentEssence}##k. Take it to #p{temple.npc.della}# in the Temple of Time.`)
	return true
end

export type DellaStep = {
	quest: number,
	offer: { string },
	accepted: string,
	declined: string,
	pending: string,
	done: string,
}

-- Della's steps in order, from Quest.wz Say.img
local dellaSteps: { DellaStep } = {
	{
		quest = temple.quest.dimensionalSchism,
		offer = {
			"Oh, sorry. I'm laying my problems on you. Let me get to the point. See, another crack has opened up in the Temple of Time! I don't want to be presumptuous, but I think that's kind of bad.",
			"I was snooping around in there and I think maybe I had gone into the past. It's not a big deal, but then I accidentally stumbled on to the entrance to an altar! You know who was in there? I bet you already do, but it was really scary to me...",
			"It was Arkarium! I might have even seen Rhinne, the Goddess of Time! I'm not sure. My glasses aren't so good and then some monsters saw my hat poking out from behind a pillar and they chased me off.",
			"So, since you're a big brave adventurer, I think your job is to go into the secret passage and see what Arkarium is up to! I mean, if you don't mind. I don't mean to tell you what to do with your time...",
		},
		accepted = "When I was getting chased out, I saw a place with three doors. At least, I think it was. I was really scared and my glasses were all fogged up, but there may have been a fountain, or a statue, or somebody standing very still? Does that help?",
		declined = "Did I come off as too pushy? I just can't tell sometimes. I'm so sorry.",
		pending = "There just HAS to be a Dimensional Schism! I just know there is! Would you have time to check again? Look for the secret passage by the statue-fountain in #m270000000#.",
		done = "Ah, that's where it was! Now I remember... I think.",
	},
	{
		quest = temple.quest.arkariumsBarrier,
		offer = {
			"I think it's too dangerous to get into that passage right now. Arkarium's a really powerful wizard and my hiding abilities don't really help much when a crazy old guy is throwing fireballs around.",
			"Do you think you could break Arkarium's warding spells? If you can, maybe all his guards won't notice when we come down after him!",
			"So, I guess your next job would be to break into the Dimensional Schism!",
		},
		accepted = "First off, I think we're going to need the Lambent Essence from Neinheart. That thing is really strong! Then, if we could get some Dragon Warrants from the monsters in Leafre, maybe we could combine them to break the wards!",
		declined = "Do you have a better idea? I'm not really the idea type.",
		pending = "We're going to need 1 Lambent Essence and 50 Dragon Warrants to get inside. Hurry, if you have time.",
		done = "I knew I could count on you. Give me just a second and I'll see if I can figure it out!",
	},
	{
		quest = temple.quest.infiltrate,
		offer = {
			"Wow, you're back and you got the Lambent Essence? That's crazy! What about the Dragon Warrants?",
			"Great! These aren't for the spell, I just wanted them. Keeping them in my pocket makes me feel brave! Well, more brave. A little.",
			"Anyway, here's the real mission!",
		},
		accepted = "If you can defeat all the corrupted guards in the Temple of Darkness Corridor, you should be able to use the Lambent Essence to break Arkarium's warding spells.\r\nDon't try to use the Lambent Essence before the guards are gone, but it should work just like any other item once the coast is clear!",
		declined = "Aww, are you mad about the Dragon Warrants? I really DID need them. I promise!",
		pending = "Do you think you can get into the Dimensional Schism and defeat all the corrupted guards? You'll have to use that Lambent Essence as soon as you can so the other guards in the area don't detect your presence!",
		done = "Wow, I could never have pulled that off! Some of my sneaking skills must have rubbed off on you.",
	},
	{
		quest = temple.quest.judgment,
		offer = { "You're on your own from here out. You really outclassed me! I'll just hide so I don't get in the way." },
		accepted = "The only way to Arkarium's Altar is through all those corrupted guards and monk trainees.",
		declined = "Do you have a better idea? I'm not really the idea type.",
		pending = "Take down 100 #o9300301#s and 100 #o9300302#s. You'll never make it to Arkarium if you leave them wandering around!",
		done = "I think this is the end! Come talk to me again if you feel like it.",
	},
	{
		quest = temple.quest.arkariumsEnd,
		offer = { "I think you're really tough enough to beat up Arkarium! If you can take the #bSecret Passage#k, you should be able to get to his altar. This is what we're all working for! This is the safety of Maple World!" },
		accepted = "You can do it! Even though you'll probably end up getting turned into a toad or something. Those wizard-types just scare my hat off!",
		declined = "Oh well. I guess Neinheart will want ME to do it. I wish I wasn't such a wimp, but I'll give it a shot!",
		pending = "The Dimensional Schism still seems to be leaking dark energy into our world. That means Arkarium is still in there! Can you take him down?",
		done = "Neinheart will want to know how you did!",
	},
}

-- 20755's start act gives the essence: a lost one is given again while the barrier stands
local function replaceEssence(npc: Npc, user: User, quest: Quest): boolean
	if quest.id ~= temple.quest.infiltrate or quest.record == temple.record.barrierBroken then
		return false
	end
	if user:hasItem(temple.item.lambentEssence) then
		return false
	end
	if not user:gainItem(temple.item.lambentEssence) then
		npc:sayOk("Make room in your Use inventory for the Lambent Essence.")
		return true
	end
	npc:sayOk("You lost the Lambent Essence? Good thing I made a spare! Use it in the Temple of Darkness Corridor once the guards are gone.")
	return true
end

local function della(npc: Npc, user: User): boolean
	local toTheTemple = user:quest(temple.quest.toTheTemple)
	if toTheTemple.state == mihile.kStarted then
		npc:sayNext("Oh jeez! I've been waiting on some help from Neinheart! He sent you, right? I was starting to worry about you because you took so long. This place is dangerous!")
		if not toTheTemple:complete(npc.id) then
			npc:sayOk(refusal)
			return true
		end
		npc:sayOk("The m-monsters here are way strong. it's a good thing I don't stand out very much. None of them really even seem to notice me...")
		return true
	end
	for _, step in dellaSteps do
		local quest = user:quest(step.quest)
		if quest.state == mihile.kStarted then
			if not quest:canComplete(npc.id) then
				if not replaceEssence(npc, user, quest) then
					npc:sayOk(step.pending)
				end
				return true
			end
			if not quest:complete(npc.id) then
				npc:sayOk(refusal)
				return true
			end
			openStainedSouls(user)
			npc:sayOk(step.done)
			return true
		end
		if quest.state == mihile.kNotStarted then
			if not quest:canStart(npc.id) then
				return false
			end
			for index, line in step.offer do
				if index < #step.offer then
					npc:sayNext(line)
				elseif not npc:askAccept(line) then
					npc:sayOk(step.declined)
					return true
				end
			end
			if quest.state ~= mihile.kNotStarted or not quest:start(npc.id) then
				npc:sayOk(refusal)
				return true
			end
			npc:sayOk(step.accepted)
			return true
		end
	end
	return false
end

-- Neinheart, Shinsoo and Della: false when the user is no Mihile or no Temple of Time step applies
function temple.npcTalk(npc: Npc, user: User): boolean
	if not mihile.isMihile(user) then
		return false
	end
	if npc.id == mihile.npc.neinheart then
		return neinheart(npc, user)
	end
	if npc.id == mihile.npc.shinsoo then
		return shinsoo(npc, user)
	end
	if npc.id == temple.npc.della then
		return della(npc, user)
	end
	return false
end

-- cygnus_AK (270000000 cygnus_in): QR 20752, then the copy the open step needs, else the public Schism
function temple.enterSchism(user: User)
	local found = user:quest(temple.quest.dimensionalSchism)
	if found.state == mihile.kStarted and found.record ~= temple.record.found then
		found:setRecord(temple.record.found)
		user:message("You found the secret passage into the Dimensional Schism. Tell Della where it is.")
	end
	if user:questState(temple.quest.infiltrate) == mihile.kStarted then
		user:createInstance(temple.event, temple.field.corridor)
	end
	local soulHunt = user:questState(temple.quest.stainedSoul) == mihile.kStarted and not user:hasItem(temple.item.stainedSoul)
	if user:questState(temple.quest.judgment) == mihile.kStarted or user:questState(temple.quest.arkariumsEnd) == mihile.kStarted or soulHunt then
		user:createInstance(temple.event, temple.field.dimensionalSchism)
	end
	user:warp(temple.field.dimensionalSchism, "out00")
end

-- cygnus_q20754 (130000000 in00): the Hallowed Ground while 20754 is open
function temple.enterHallowedGround(user: User)
	if user:questState(temple.quest.lambentEssence) ~= mihile.kStarted then
		user:message("A sacred barrier blocks the way.")
		return
	end
	user:warp(temple.field.hallowedGround, "out00")
end

-- in_cygnusAK (272030300 AkayrumEnter): the Altar of the user's copy, or a new copy for the fight
function temple.enterAltar(user: User)
	if user.instanceId ~= temple.kSharedInstance then
		user:warp(temple.field.altar)
	end
	local soulHunt = user:questState(temple.quest.stainedSoul) == mihile.kStarted and not user:hasItem(temple.item.stainedSoul)
	if user:questState(temple.quest.arkariumsEnd) == mihile.kStarted or soulHunt then
		user:createInstance(temple.event, temple.field.altar)
	end
	user:message("A dark power seals the way to the Altar.")
end

-- out_cygnusAK (272030400 out00)
function temple.leaveAltar(user: User)
	if not user:speaker(temple.npc.statue):askYesNo("Would you like to leave?") then
		return
	end
	user:warp(temple.field.threeDoors, "cygnus_in")
end

-- outPrison (272030410 out00): back to the Altar of the copy
function temple.leavePrison(user: User)
	if user.instanceId ~= temple.kSharedInstance then
		user:warp(temple.field.altar)
	end
	user:warp(temple.field.threeDoors, "cygnus_in")
end

-- summon_m9300301 (927010000 on entry): Map.wz places the 7 guards once (mobTime -1) in each copy
function temple.enterCorridor(user: User)
	local quest = user:quest(temple.quest.infiltrate)
	if quest.state ~= mihile.kStarted then
		return
	end
	if user.instanceId == temple.kSharedInstance then
		user:createInstance(temple.event, temple.field.corridor)
	end
	if quest.record ~= temple.record.barrierBroken then
		user:message("Defeat all the corrupted guards, then use the Lambent Essence to break Arkarium's barrier.")
	end
end

-- consume_2430564: in the user's Corridor copy with 20755 open and no guard alive, QR 20755 "Complete"
function temple.useEssence(npc: Npc, user: User, item: Item)
	local quest = user:quest(temple.quest.infiltrate)
	if quest.state ~= mihile.kStarted or quest.record == temple.record.barrierBroken then
		npc:sayOk("#b(The Lambent Essence glows faintly. There is no barrier here to break.)#k", { playerSpeaks = true })
		return
	end
	if user.fieldId ~= temple.field.corridor or user.instanceId == temple.kSharedInstance then
		npc:sayOk("#b(Arkarium's barrier is in the Temple of Darkness Corridor, through the secret passage in the Three Doors.)#k", { playerSpeaks = true })
		return
	end
	if user.field:mobCount(temple.mob.corruptedGuard) > 0 then
		npc:sayOk("#b(The guards would see you. Defeat all the corrupted guards first.)#k", { playerSpeaks = true })
		return
	end
	if not user:removeItem(item.id, 1) then
		return
	end
	quest:setRecord(temple.record.barrierBroken)
	npc:sayOk("#b(The Lambent Essence shatters Arkarium's barrier. Report back to Della.)#k", { playerSpeaks = true })
end

return temple
