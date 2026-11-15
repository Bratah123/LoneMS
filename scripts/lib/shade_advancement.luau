--!strict
-- The Shade 3rd and 4th job, the return from 38064 and the level-gated quests
local direction = require("lib/direction")
local shade = require("lib/shade")
local advancement = {}

local quest = shade.quest
local field = shade.field

-- game::field::kSharedInstance, the instance id of a field nobody owns
local kSharedInstance = 0

advancement.event = {
	timeCapsule = "shade_time_capsule",
	antechamber = "shade_antechamber",
}

-- The Time Capsules on the Castle Wall Corner floor (y 43): the first x, the step
local kCapsuleCount = 8
local kCapsuleFirstX = 1111
local kCapsuleStepX = 175
-- 2119007 / 2119008 frame origin is the box center (34 px tall, origin y 17)
local kCapsuleY = 26

-- The 38075 complete demand's exVariable, which must hold shade.clear
local kCapsuleKey = "clear"

-- How long the photo from the Time Capsule stays on screen
local kPictureMs = 3000

-- Frame delays of effect/tuto/closeeyes/0 and effect/story/lucid/0
local kCloseEyesMs = 2480
local kCloseEyesEffect = "Effect/Direction15.img/effect/tuto/closeeyes/0"
local kLucidMs = 1500

-- The Omens stand on the antechamber floor (y 71, x -847..1180)
local kOmenCount = 6
local omenX = { -450, -220, 10, 240, 470, 700 }
local kOmenY = 60

-- The Master Omen faces the player across the temple floor at y -78
local kMasterOmenX = 500
local kMasterOmenY = -85

-- Seconds between the last kill and the warp that brings the user to onEnter
local kClearedDelaySeconds = 2

-- QuestEx key of 38072 holding the field the Dimensional Mirror was used in
local kReturnFieldKey = "returnField"

-- 302000000's Map.wz lvLimit
local kAthenaeumLevel = 100

-- The record the 32101 start demand reads (no Quest.wz entry)
local kEllinelRecord = 32147
local kEllinelReady = "1"

local function think(user: User, lines: { string })
	local spoken: { direction.Line } = {}
	for _, line in lines do
		table.insert(spoken, { player = true, text = line })
	end
	direction.talk(user, spoken)
end

local function scene(user: User, lines: { direction.Line })
	direction.begin(user, { lock = false })
	direction.talk(user, lines)
	direction.finish(user)
end

local function needsTimeCapsule(user: User): boolean
	if not shade.isAdvanced(user) then
		return false
	end
	local first = user:questState(quest.mostImportant1)
	return first == shade.kStarted
		or (first == shade.kCompleted and user:questState(quest.mostImportant2) ~= shade.kCompleted)
end

local function needsAntechamber(user: User): boolean
	return shade.isAdvanced(user)
		and user:questState(quest.foreignerAtHome) == shade.kCompleted
		and user:questState(quest.brokenSeal) ~= shade.kCompleted
end

-- lionCastle_enter: a Shade on 38074 / 38075 walks into a private castle
function advancement.enterCastle(user: User)
	if needsTimeCapsule(user) then
		user:createInstance(advancement.event.timeCapsule, field.castleEntrance)
	end
end

-- q38074s: the player sets out for the Lion King's Castle
function advancement.offerCastle(user: User, current: Quest)
	if current.state ~= shade.kNotStarted then
		return
	end
	local own = user:speaker(0)
	local options = { playerSpeaks = true }
	if user.job == shade.job.first then
		own:sayOk("(The Lion King's Castle can wait. I have to return to Maple World and take my 2nd job advancement first.)", options)
		return
	end
	own:sayNext("There's no question that I... have been erased from everyone's memories. But if it's just me, then they must have holes in their memories. They would know that at least SOMEONE was there.", options)
	if not own:askAccept("If it's not just that my existence is being wiped from their memories... Then perhaps there are other possibilities. Should I head out now?\r\n#r(You will be moved directly to the map if you accept.)#k", options) then
		return
	end
	if not current:start() then
		return
	end
	user:warp(field.desolateMoor, 2)
end

-- map921110300: the castle entrance monologue completes 38074
function advancement.castleEntrance(user: User)
	if not needsTimeCapsule(user) then
		return
	end
	if user.instanceId == kSharedInstance then
		user:createInstance(advancement.event.timeCapsule, field.castleEntrance)
	end
	local first = user:quest(quest.mostImportant1)
	if first.state ~= shade.kStarted then
		return
	end
	scene(user, {
		{ player = true, text = "This castle used to be so grand, and now it's all in ruins. If I remember correctly, there's a way in somewhere around here." },
	})
	first:setRecord(shade.clear)
	first:forceComplete()
end

-- map921110301: 38075 starts at the Castle Wall Corner
function advancement.castleWall(user: User)
	if not needsTimeCapsule(user) or user:questState(quest.mostImportant1) ~= shade.kCompleted then
		return
	end
	if user.instanceId == kSharedInstance then
		user:createInstance(advancement.event.timeCapsule, field.castleWall)
	end
	local second = user:quest(quest.mostImportant2)
	if second.state == shade.kNotStarted and not second:forceStart() then
		return
	end
	scene(user, {
		{ player = true, text = "I think I'm at the right place, but why are there so many boxes? I suppose I need to break them one at a time." },
	})
	user:message("Use normal attacks to break the wooden boxes.", "gameDesc")
end

-- shade_time_capsule onEnter: one real Time Capsule among seven fakes
function advancement.timeCapsuleEnter(instance: Instance, user: User, fieldId: number)
	if fieldId ~= field.castleWall or instance.state.capsules ~= nil then
		return
	end
	if user:questState(quest.mostImportant1) ~= shade.kCompleted or user:questState(quest.mostImportant2) == shade.kCompleted then
		return
	end
	instance.state.capsules = true
	local real = math.random(kCapsuleCount)
	for slot = 1, kCapsuleCount do
		local template = if slot == real then shade.reactor.realTimeCapsule else shade.reactor.fakeTimeCapsule
		instance:spawnReactor(fieldId, template, kCapsuleFirstX + (slot - 1) * kCapsuleStepX, kCapsuleY)
	end
end

-- reactor real_timecapsule: the keepsakes and the photo complete 38075
function advancement.openTimeCapsule(user: User)
	local second = user:quest(quest.mostImportant2)
	if second.state ~= shade.kStarted then
		return
	end
	direction.begin(user, { lock = false })
	think(user, {
		"This must be it. I know we promised to open it together, guys, but I'm sure you'd all understand.",
		"This is definitely Phantom's. A scroll? Hm, Luminous must've put it in. This whetstone must've been used to sharpen Maha. He DOES cherish Maha...",
		"What's this black thing? Ah, Afrien's scale. And this... the token of the Ruler of the Elves. I wonder if Mercedes really meant to put this in here. I thought it was supposed to be really important.",
		"And the last is...",
	})
	user:showDirectionEffect(shade.effect.picture, kPictureMs, 0, 0)
	user:delay(kPictureMs)
	direction.finish(user)
	second:setEx(kCapsuleKey, shade.clear)
	second:forceComplete()
end

-- reactor fake_timecapsule: a box that holds nothing
function advancement.openFakeCapsule(user: User)
	if user:questState(quest.mostImportant2) == shade.kStarted then
		user:message("Just an old box...", "gameDesc")
	end
end

-- q38076s: the 3rd job, from 2510 only
function advancement.thirdJob(user: User, current: Quest)
	if current.state == shade.kCompleted then
		return
	end
	if user.job == shade.job.first then
		think(user, { "Advance at level 30 first." })
		return
	end
	if user.job ~= shade.job.second and user.job ~= shade.job.third and user.job ~= shade.job.fourth then
		return
	end
	think(user, {
		"I remember now. I put in a photograph. A photo, the only one, with everyone... They told me to put my most prized possession in, and that was it. Good choice, I guess.",
		"Now I'm sure. The world has #e#rCOMPLETELY forgotten me.#n#k\r\nThere are absolutely no traces of me anywhere.",
	})
	if current.state == shade.kNotStarted and not current:forceStart() then
		return
	end
	if not current:forceComplete() then
		return
	end
	if user.job == shade.job.second then
		user:setJob(shade.job.third)
	end
end

-- Athena Pierce (1012100): the end of 38064
local function inescapableCycle(npc: Npc, current: Quest)
	local player = { playerSpeaks = true }
	npc:sayNext("Athena, I need your help. Now, this is going to sound weird, but...", player)
	npc:sayNextPrev("Excuse me, do I know you? You must be new in town. I'd like to help you, but honestly it's quite rude to barge in like that.")
	npc:sayNextPrev("I... I... I'm sorry. I must've... made a mistake.", player)
	if current:complete(npc.id) then
		npc:sayOk("(Even Athena Pierce forgot me... It's never going to end, is it?)", player)
	end
end

-- Temple Keeper (2140000): the end of 38065
local function whereItStarted(npc: Npc, current: Quest)
	npc:sayNext("We are not accepting regular visitors at the moment. Please leave.")
	current:complete(npc.id)
end

-- Temple Keeper (2140000): the start of 38066
local function foreignerAtHome(npc: Npc, current: Quest)
	local player = { playerSpeaks = true }
	npc:sayNext("The center door... Are you talking about the #rGate of the Present#k? Unfortunately, it is closed. The Black Mage was sealed in there until recently, but no one has entered since the seal broke.")
	npc:sayNextPrev("Is there any way for me to get in?", player)
	npc:sayNextPrev("I think not. It is said that #rthe Gate of the Present is open to those who are not part of this world#k. That means that people like us, of Maple World, cannot enter.")
	if npc:askAccept("(Open to those who are not part of this world... I have been erased from this world. Perhaps I can enter after all.)", player) then
		current:start(npc.id)
	end
end

-- talkToPresent: 38066 ends at the Gate of the Present and opens the temple
function advancement.gateOfThePresent(user: User)
	if shade.isAdvanced(user) then
		local foreigner = user:quest(quest.foreignerAtHome)
		if foreigner.state == shade.kStarted then
			foreigner:setRecord(shade.clear)
			if shade.forceCompleteAndPay(user, quest.foreignerAtHome) then
				user:createInstance(advancement.event.antechamber, field.antechamber)
			end
		elseif needsAntechamber(user) then
			user:createInstance(advancement.event.antechamber, field.antechamber)
		end
	end
	user:message("The Gate of the Present looms in the middle of the Temple of Time.")
end

-- map927030060 / map927030070: a lone Shade in a base field gets a copy
function advancement.templeEnter(user: User, fieldId: number)
	if user.instanceId == kSharedInstance and needsAntechamber(user) then
		user:createInstance(advancement.event.antechamber, fieldId)
	end
end

local function antechamberEnter(instance: Instance, user: User, fieldId: number)
	local traces = user:quest(quest.tracesBlackMage)
	if traces.state == shade.kNotStarted and user:questState(quest.foreignerAtHome) == shade.kCompleted then
		traces:forceStart()
	end
	if traces.state ~= shade.kStarted or traces.record == shade.clear then
		return
	end
	if instance.state.omensCleared == true then
		traces:setRecord(shade.clear)
		user:message("The Omens are gone. The way into the Black Mage's Temple is open.", "gameDesc")
	elseif instance.state.omens == nil then
		instance.state.omens = true
		for index = 1, kOmenCount do
			instance:spawnMobs(fieldId, shade.mob.omen, omenX[index], kOmenY)
		end
		user:message("Eliminate all Omens guarding the Black Mage's Antechamber.", "gameDesc")
	end
end

local function innerTempleEnter(instance: Instance, user: User, fieldId: number)
	local seal = user:quest(quest.brokenSeal)
	if seal.state == shade.kNotStarted and user:questState(quest.tracesBlackMage) == shade.kCompleted then
		seal:forceStart()
	end
	if seal.state ~= shade.kStarted or seal.record == shade.clear then
		return
	end
	if instance.state.masterOmenDead == true then
		seal:setRecord(shade.clear)
		user:message("The Master Omen is gone. Go see the Seal Stone of Time.", "gameDesc")
	elseif instance.state.masterOmen == nil then
		instance.state.masterOmen = true
		instance:spawnMobs(fieldId, shade.mob.masterOmen, kMasterOmenX, kMasterOmenY)
		user:message("Defeat the Master Omen.", "gameDesc")
	end
end

-- shade_antechamber onEnter
function advancement.antechamberOnEnter(instance: Instance, user: User, fieldId: number)
	if fieldId == field.antechamber then
		antechamberEnter(instance, user, fieldId)
	elseif fieldId == field.innerTemple then
		innerTempleEnter(instance, user, fieldId)
	end
end

-- shade_antechamber onMobDie: the warp back into the field runs onEnter
function advancement.antechamberOnMobDie(instance: Instance, templateId: number, fieldId: number)
	if templateId == shade.mob.omen and instance:mobCount(fieldId, shade.mob.omen) == 0 then
		instance.state.omensCleared = true
		instance:setTimer("omensCleared", kClearedDelaySeconds)
	elseif templateId == shade.mob.masterOmen then
		instance.state.masterOmenDead = true
		instance:setTimer("masterOmenDead", kClearedDelaySeconds)
	end
end

-- shade_antechamber onTimer
function advancement.antechamberOnTimer(instance: Instance, name: string)
	if name == "omensCleared" then
		instance:warpAll(field.antechamber)
	elseif name == "masterOmenDead" then
		instance:warpAll(field.innerTemple)
	end
end

-- 927030060_PT: the way into the Black Mage's Temple once the Omens fell
function advancement.antechamberDoor(user: User)
	local traces = user:quest(quest.tracesBlackMage)
	if traces.state == shade.kStarted and traces.record == shade.clear then
		traces:complete()
	end
	if user:questState(quest.tracesBlackMage) == shade.kCompleted then
		user:warp(field.innerTemple, "sp")
		return
	end
	user:message("The Omens' darkness still seals the way.", "gameDesc")
end

-- Broken Seal Stone (2159468): the end of 38068, or a way out of the temple
function advancement.sealStone(npc: Npc, user: User)
	local seal = user:quest(quest.brokenSeal)
	if shade.isAdvanced(user) and seal.state == shade.kStarted then
		if not seal:canComplete(npc.id) then
			npc:sayOk("(The Master Omen's dark aura still surrounds the Seal Stone. Defeat it first.)")
			return
		end
		local player = { playerSpeaks = true }
		npc:sayNext("It's completely shattered. I knew it was going to be... I guess I should be happy that my sacrifice kept Maple World safe for hundreds of years. But that's such a small comfort after everything I've been through.", player)
		npc:sayNextPrev("I don't regret my choice. It was the only way to save Maple World. But... knowing what I know now...", player)
		if seal:complete(npc.id) then
			user:warp(field.threeDoors, "in02")
		end
	end
	if npc:askYesNo("(The Seal Stone of Time has been completely shattered.)\r\n\r\nLeave the temple?") then
		user:warp(field.threeDoors, "in02")
	end
end

-- q38069s: the dream of the Black Mage, played where the player stands
function advancement.longNightmare(user: User, current: Quest)
	if current.state == shade.kCompleted then
		return
	end
	direction.begin(user, { lock = false })
	think(user, { "(Why am I so sleepy all of a sudden? This isn't natural... It's like a great force is pressing down on me. I can't... resist...)" })
	user:showDirectionEffect(kCloseEyesEffect, kCloseEyesMs, 0, 0)
	user:delay(kCloseEyesMs)
	direction.talk(user, {
		{ speaker = shade.npc.blackMage, text = "So, you still linger in this world. Tell me... do you regret it? The choice you made on that day?" },
		{ player = true, text = "Black Mage...! How are you here?" },
		{ speaker = shade.npc.blackMage, text = "Everyone has forgotten you. Everyone but me. You still exist only because I, a Transcendent, remember you. When I am gone, you will vanish with me." },
	})
	user:showDirectionEffect(shade.effect.lucid, kLucidMs, 0, 0)
	user:delay(kLucidMs)
	think(user, { "(Who is that? The one who has been pursuing Mercedes...?)" })
	direction.finish(user)
	if current.state == shade.kNotStarted and not current:forceStart() then
		return
	end
	shade.forceCompleteAndPay(user, current.id)
end

-- Cygnus (1101000): the end of 38078
local function meetingEmpress(npc: Npc, current: Quest)
	local player = { playerSpeaks = true }
	npc:sayNext("So, you're the descendant of Aria? You resemble her, you know. I bet you gave Phantom a start.", player)
	npc:sayNextPrev("Oh, my! Who are you? Do you know of Aria and Phantom?")
	npc:sayNextPrev("You could say we're old acquaintances. We had no love for the Black Mage, that's for sure. And that's why I'm here, to see if there's any info on the Black Mage that you're willing to share.", player)
	npc:sayNextPrev("Hm... There is, if you would be willing to help us.")
	npc:sayNextPrev("Help you? You're awfully trusting, aren't you? It's a big leap from sharing information to cooperating.", player)
	npc:sayNextPrev("I may be young, but I can tell honesty when I see it. So please, join us. Fight the Black Mage with us.")
	npc:sayNextPrev("What exactly do you need me to do?", player)
	if not npc:askAccept("Join the Alliance. The Black Mage is the greatest threat Maple World has ever faced. Our Alliance shares information and coordinates our efforts against his forces. What say you?") then
		return
	end
	npc:sayNext("I'm willing to help, but I need information now. The sooner I get it, the sooner I can resolve my own issues.", player)
	npc:sayNextPrev("I understand. It is a shame you missed the first Continental Conference, but I will never turn down aid.")
	npc:sayNextPrev("Let me briefly go over the birth of the Alliance and the Continental Conference first. This is how it all began...")
	current:complete(npc.id)
end

-- unityPortal: the Grand Athenaeum, for a Shade on the 4th job line
function advancement.dimensionalMirror(npc: Npc, user: User): boolean
	if not shade.isAdvanced(user) then
		return false
	end
	if user.job ~= shade.job.fourth and user:questState(quest.allRecords) == shade.kNotStarted then
		return false
	end
	if npc:askMenu("The #bDimensional Mirror#k shows a place you are searching for.", { "Grand Athenaeum" }) ~= 0 then
		return true
	end
	if user.level < kAthenaeumLevel then
		npc:sayOk(`Only those at level {kAthenaeumLevel} or higher may enter the #b#m{field.grandAthenaeum}##k.`)
		return true
	end
	local origin = if user.instanceId == kSharedInstance then user.fieldId else field.henesys
	user:quest(quest.allRecords):setEx(kReturnFieldKey, tostring(origin))
	user:warp(field.grandAthenaeum, "sp")
	return true
end

-- Library_out: back to the field the Dimensional Mirror was used in
function advancement.leaveAthenaeum(user: User)
	local stored = tonumber(user:questEx(quest.allRecords, kReturnFieldKey))
	local target = field.henesys
	if stored ~= nil and stored > 0 and stored == math.floor(stored) and stored ~= field.grandAthenaeum then
		target = stored
	end
	user:warp(target)
end

-- Thales (2500002): the end of 38072
local function allRecords(npc: Npc, current: Quest)
	npc:sayNext("Knowledge is food for the mind! There's NEVER a bad time for a good read.")
	current:complete(npc.id)
end

-- Thales (2500002): the start of 38073
local function offerNoLookingBack(npc: Npc, current: Quest)
	npc:sayNext("I know what you're thinking. Does this place have all the records of this world? Of course! Even the smallest, most pointless details are here. That's what makes this place so special.")
	npc:sayNextPrev("Now, I can't just let you go browsing through freely. I can't just let anyone read about what Chief Stan does when he thinks no one is looking, can I?")
	if not npc:askAccept("Here's how this works. Give me some #e#rkeywords#k#n about the topic you're interested in, and I'll recommend you books based on that.") then
		npc:sayOk("Well, you're being stubborn, but I can be more stubborn.")
		return
	end
	if current:start(npc.id) then
		npc:sayOk("Let me know your #e#rkeywords#k#n when you're ready.")
	end
end

local function keyword(npc: Npc, prompt: string, choices: { string }, correct: number): boolean
	if npc:askMenu(prompt, choices) == correct then
		return true
	end
	npc:sayOk("(That is not it.)", { playerSpeaks = true })
	return false
end

-- q38073e: the keywords at Thales, then the 4th job from 2511 only
function advancement.noLookingBack(npc: Npc, user: User, current: Quest)
	if current.state ~= shade.kStarted then
		return
	end
	if not keyword(npc, "Did you think of a keyword? What word do you want to search?", { "Black Mage", "Chief Stan" }, 0) then
		return
	end
	npc:sayNext("Black Mage, huh? That's a pretty big topic. I'm seeing titles like The Sealing of the Black Mage, Commanders of the Black Mage, Appearance of the Black Mage... 3849 results.")
	if not keyword(npc, "You need to narrow down your search. What do you want to search for?", { "The Black Mage's Commanders", "The Black Mage's Resurrection" }, 1) then
		return
	end
	npc:sayNext("The Black Mage's Resurrection... Interesting, that's just one book. But uh... There's a problem.")
	if not keyword(npc, "This book isn't available to the public. I'm sorry, but I can't help you with this one. Do you happen to have another search in mind?", { "Temple of Time", "Seal of Time" }, 1) then
		return
	end
	npc:sayNext("Seal of Time... There's a book about the Seal of Time that locked up the Black Mage. Let's see, let's see... Ah, so that's what happened...")
	if not keyword(npc, "There's a book called #rThe Black Mage and the Five Heroes#k that's probably everything you're looking for. You want to search for anything else?", { "(You whisper something.)", "No, that's all." }, 0) then
		return
	end
	local player = { playerSpeaks = true }
	npc:sayNext("Really? Is that your name? I love doing name searches for people! Let's see what your life is like...")
	npc:sayNextPrev("No, it's fine. Don't search my name.", player)
	npc:sayNextPrev("Why? You got a lot of secrets or something? Ah well, everyone has secrets, I suppose. Very well.")
	npc:sayNextPrev("(Maybe there are records of me here, if the library truly has ALL the records of the world. I have to keep pressing forward.)", player)
	npc:sayNextPrev("(I won't dwell on the past, even if means more pain!)", player)
	if not current:complete(npc.id) then
		return
	end
	if user.job == shade.job.third then
		user:setJob(shade.job.fourth)
	end
end

-- Mercedes (2159480): the end of 38077
local function evenIfYouForget(npc: Npc, current: Quest)
	local player = { playerSpeaks = true }
	npc:sayNext("You came to see me? Who are you?")
	npc:sayNextPrev("I'm... Ah, nobody special. Just a #ewanderer passing by#n, wanting to meet the queen if I could.", player)
	npc:sayNextPrev("Oh! In that case, welcome. You seem like a very charming sort... Nicer than other adventurers I've met. Huh, it's strange... I almost feel like I've known you forever.")
	npc:sayNextPrev("That's... kind of you to say. Really. Anyway, I've done what I came to do here, so I'll be moving on. It was a pleasure to meet you... Mercedes.", player)
	npc:sayNextPrev("I... Yes, a pleasure to meet you too. Maybe... Maybe our paths will cross again someday. I hope...")
	if not current:complete(npc.id) then
		npc:sayOk("Make room in your Equip inventory first.", player)
	end
end

-- q38079s: Fanzy asks for help at the Ellinel Fairy Academy
function advancement.offerEllinel(user: User, current: Quest)
	if current.state ~= shade.kNotStarted then
		return
	end
	local fanzy = user:speaker(shade.npc.fanzy)
	fanzy:sayNext("Meow! You there! Something's up at the #bEllinel Fairy Academy#k, and the fairies won't listen to a cat like me.")
	if not fanzy:askAccept(`Would you lend me a paw? Meet me at the #b#m{field.northForest}##k and I'll tell you everything.`) then
		return
	end
	if not current:start() then
		return
	end
	if user.fieldId == field.northForest then
		fanzy:sayOk("Talk to me when you're ready. Mrow!")
		return
	end
	if fanzy:askYesNo(`I can take you to the #b#m{field.northForest}##k right now. Shall we go?`) then
		user:warp(field.northForest)
	end
end

-- q38079e: Fanzy's request, which opens the Ellinel Fairy Academy line
function advancement.arriveEllinel(npc: Npc, user: User, current: Quest)
	if current.state ~= shade.kStarted then
		return
	end
	npc:sayNext("You came! Meow! The fairies of Ellinel are in an uproar, and they won't let anyone near their academy.")
	if not current:complete(npc.id) then
		return
	end
	shade.setRecord(user, kEllinelRecord, kEllinelReady)
	npc:sayOk("Talk to me again when you're ready to head to the academy. Mrow!")
end

local function serve(npc: Npc, user: User, current: Quest, ending: boolean)
	local id = current.id
	if id == quest.inescapableCycle then
		inescapableCycle(npc, current)
	elseif id == quest.whereItStarted then
		whereItStarted(npc, current)
	elseif id == quest.foreignerAtHome then
		foreignerAtHome(npc, current)
	elseif id == quest.meetingEmpress then
		meetingEmpress(npc, current)
	elseif id == quest.allRecords then
		allRecords(npc, current)
	elseif id == quest.noLookingBack then
		if ending then
			advancement.noLookingBack(npc, user, current)
		else
			offerNoLookingBack(npc, current)
		end
	elseif id == quest.evenIfYouForget then
		evenIfYouForget(npc, current)
	elseif id == quest.ellinelAcademy then
		if ending then
			advancement.arriveEllinel(npc, user, current)
		else
			advancement.offerEllinel(user, current)
		end
	end
end

-- Quests whose start serve plays; the rest are offered, then ended at once
local startScenes: { [number]: boolean } = {
	[quest.foreignerAtHome] = true,
	[quest.noLookingBack] = true,
	[quest.ellinelAcademy] = true,
}

local function offerThenServe(npc: Npc, user: User, current: Quest)
	if not npc:askAccept(`Will you take on #b{current.name}#k?`) then
		return
	end
	if not current:start(npc.id) then
		return
	end
	local started = user:quest(current.id)
	if started:canComplete(npc.id) then
		serve(npc, user, started, true)
	end
end

-- The quests each NPC starts or ends, in line order
local talks: { [number]: { number } } = {
	[shade.npc.athena] = { quest.inescapableCycle },
	[shade.npc.templeKeeper] = { quest.whereItStarted, quest.foreignerAtHome },
	[shade.npc.cygnus] = { quest.meetingEmpress },
	[shade.npc.thales] = { quest.allRecords, quest.noLookingBack },
	[shade.npc.mercedes] = { quest.evenIfYouForget },
	[shade.npc.fanzy] = { quest.ellinelAcademy },
}

-- Lines for a quest in progress whose end is not reached yet
local waiting: { [number]: string } = {
	[quest.foreignerAtHome] = "It's been said that the Gate of the Present is open to those who are not part of this world.",
	[quest.noLookingBack] = "Let me know your #e#rkeywords#k#n when you're ready.",
}

-- Serves the line's quests at this NPC, false when it has none to serve
function advancement.npcTalk(npc: Npc, user: User): boolean
	if not shade.isAdvanced(user) then
		return false
	end
	local list = talks[npc.id]
	if list == nil then
		return false
	end
	for _, id in list do
		local current = user:quest(id)
		if current.state == shade.kStarted and current:canComplete(npc.id) then
			serve(npc, user, current, true)
			return true
		elseif current.state == shade.kNotStarted and current:canStart(npc.id) then
			if startScenes[id] then
				serve(npc, user, current, false)
			else
				offerThenServe(npc, user, current)
			end
			return true
		end
	end
	for _, id in list do
		local line = waiting[id]
		if line ~= nil and user:questState(id) == shade.kStarted then
			npc:sayOk(line)
			return true
		end
	end
	return false
end

return advancement
