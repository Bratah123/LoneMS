--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act6_common")

local F = common.field
local N = common.npc
local Q = common.quest
local S = common.step
local U = common.units
local K = common.scene

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	item = {} :: { [number]: (Npc, User, Item) -> () },
}

local sinkingFloorY = 65
local deckFloorY = 2
local lumiereFloorY = -237
local catwalkFloorY = 61
local forestFloorY = 150
local balloonSeconds = 3
local jumpInput = 3
local walkSpeed = 80
local transparentSpeaker = 1540544
local orchidMountSkill = 80001639
local athenaMountSkill = 80001640
local mountDays = 30
local orchidCoupon = 2433405
local athenaCoupon = 2433406
local medalOfHonor = 2432970
local medalHonorExp = 1000
local expPack = 2433117
local expPackUnits = 1
local youngOrchidActor = 1540705

local function inStory(user: User): boolean
	return user.instanceId ~= 0
end

part.enter["enter_350062900"] = function(user: User, _field: Field)
	if not inStory(user) then
		return
	end
	if common.seen(user, K.sinking) then
		user:message("Black Heaven is going down. Get out through the door on the left.")
		return
	end
	common.talk(user)
	user:tremble(true, 0, 3)
	user:delay(1500)
	common.me(user, "Black Heaven is... going down.")
	common.me(user, "I have to get out of here...")
	common.spawn(user, N.orchidActor, -40, sinkingFloorY)
	user:delay(1500)
	common.say(user, N.orchid, 0, "Hmph. Too late, it seems.")
	common.say(user, N.orchid, 2, "And who said you could finish off Gelimer without me?")
	common.say(user, N.orchid, 0, "What a shabby end for a man who thought himself a genius.")
	common.say(user, N.orchid, 1, "Doesn't it seem unfair to you? What do you even get out of all this? Saving strangers?")
	common.say(user, N.orchid, 0, "Hmph. Too worn out to even answer. How dull.")
	common.say(user, N.orchid, 2, "Fine. Up you go. And don't you dare read anything into this.")
	common.markSeen(user, K.sinking)
	common.fadeBlack(user, 1000)
	common.done(user)
	common.clearBlack(user, 0)
	core.go(user, F.pickup)
end

part.portal["out_350062900"] = function(user: User, portal: Portal)
	if not inStory(user) or not common.seen(user, K.sinking) then
		portal:refuse()
		return
	end
	core.go(user, F.pickup)
end

part.enter["enter_350063000"] = function(user: User, _field: Field)
	if not inStory(user) then
		return
	end
	user:balloonMessage("Hold still, will you?", balloonSeconds)
	user:message("Orchid hauls you over her shoulder. Head left, out of Gelimer's Quarters.")
end

part.portal["col_350063000"] = function(user: User, _portal: Portal)
	if not inStory(user) or user.fieldId ~= F.pickup then
		return
	end
	core.go(user, F.catwalk1)
end

local function balloonPortal(fieldId: number, text: string): (User, Portal) -> ()
	return function(user: User, _portal: Portal)
		if inStory(user) and user.fieldId == fieldId then
			user:balloonMessage(text, balloonSeconds)
		end
	end
end

part.enter["enter_350063001"] = function(user: User, _field: Field)
	if inStory(user) then
		user:message("Orchid carries you along the D3 catwalks. Keep heading left.")
	end
end

part.portal["col2_350063001"] = balloonPortal(F.catwalk1, "Ugh, you weigh a ton!")
part.portal["col_350063001"] = balloonPortal(F.catwalk1, "W-watch your step... I mean, mine!")
part.portal["col1_350063001"] = balloonPortal(F.catwalk1, "Ack! My foot! You clumsy oaf!")

part.enter["enter_350063002"] = function(_user: User, _field: Field) end

part.portal["col_350063002"] = function(user: User, _portal: Portal)
	local state = common.state(user)
	if state == nil or user.fieldId ~= F.catwalk2 or state.xenoroidsBlown == true then
		return
	end
	user:signalInstance("xenoroidsBlown")
	common.spawn(user, N.xenoroidA, 720, catwalkFloorY)
	common.spawn(user, N.xenoroidB, 620, catwalkFloorY)
	common.talk(user)
	user:delay(800)
	common.say(user, N.orchid, 2, "Hmph. Of all the times to get in my way!")
	common.act(user, N.xenoroidA, "die1")
	common.act(user, N.xenoroidB, "die1")
	user:fieldSound(common.sound.explosion)
	user:tremble(true, 0, 2)
	user:delay(1500)
	common.remove(user, N.xenoroidA)
	common.remove(user, N.xenoroidB)
	common.done(user)
end

part.portal["col1_350063002"] = balloonPortal(F.catwalk2, "Don't drag your feet!")

part.enter["enter_350063003"] = function(user: User, _field: Field)
	if inStory(user) then
		user:message("The deck is burning. Orchid keeps going left.")
	end
end

part.portal["col_350063003"] = function(user: User, _portal: Portal)
	if not inStory(user) or user.fieldId ~= F.deck1 then
		return
	end
	if common.seen(user, K.handOver) then
		core.go(user, F.deck2)
		return
	end
	common.spawn(user, N.athenaActor, 1850, deckFloorY)
	common.talk(user)
	user:delay(800)
	common.say(user, N.athena, 0, `Orchid? You... and #b{user.name}#k?`)
	common.say(user, N.orchid, 0, "Don't get the wrong idea.")
	common.say(user, N.orchid, 2, "Here, take them. They're so heavy my shoulders are killing me.")
	common.say(user, N.orchid, 1, "They breathed in far too much of the gas. There isn't much time.")
	common.say(user, N.orchid, 0, "Even if they live... the Retoxin may leave nothing behind but an empty shell.")
	common.say(user, N.athena, 1, "And you? Where will you go?")
	common.say(user, N.orchid, 0, "That's none of your business.")
	common.say(user, N.orchid, 3, "At the very end... Lotus was happy. Happy to be free of Gelimer.")
	common.markSeen(user, K.handOver)
	common.fadeBlack(user, 1000)
	common.done(user)
	common.clearBlack(user, 0)
	core.go(user, F.deck2)
end

part.enter["enter_350063004"] = function(user: User, _field: Field)
	if inStory(user) then
		user:message("Athena Pierce carries you on. Keep heading left.")
	end
end

part.portal["col1_350063004"] = balloonPortal(F.deck2, "Let's go. We don't have much time.")
part.portal["pt05_350063004"] = balloonPortal(F.deck2, "Just a little further!")
part.portal["col3_350063004"] = balloonPortal(F.deck2, "Stay with me!")
part.portal["pt06_350063004"] = balloonPortal(F.deck2, "Almost there...")

part.portal["col4_350063004"] = function(user: User, _portal: Portal)
	if not inStory(user) or user.fieldId ~= F.deck2 then
		return
	end
	user:fieldSound(common.sound.explosion)
	user:tremble(true, 0, 3)
	user:balloonMessage("W-watch out!", balloonSeconds)
end

part.portal["col_350063004"] = function(user: User, _portal: Portal)
	if not inStory(user) or user.fieldId ~= F.deck2 then
		return
	end
	if not common.seen(user, K.deadEnd) then
		common.talk(user)
		user:delay(600)
		common.say(user, N.athena, 2, "It's a dead end...")
		common.me(user, "I'm... so tired...")
		common.say(user, N.athena, 0, "Don't you dare give up now!")
		common.say(user, N.athena, 1, "Claudine promised she'd be here. I believe in her.")
		common.say(user, N.claudine, 2, "Bad news! Every one of our fighter planes is down!")
		common.say(user, N.athena, 2, "Then how are we supposed to...?")
		common.say(user, N.claudine, 3, "#rJump!#k")
		common.done(user)
		common.markSeen(user, K.deadEnd)
	end
	while not core.input(user, jumpInput) do
		if not common.ask(user, "The Lumiere is sliding past below. Try the jump again?") then
			user:message("Talk to Epic in the Conference Room when you want to try again.")
			core.go(user, core.hub)
			return
		end
	end
	core.go(user, F.falling)
end

part.enter["enter_350063005"] = function(user: User, _field: Field)
	if not inStory(user) then
		return
	end
	common.lock(user)
	user:setVanish(true)
	user:delay(600)
	core.still(user, "fall", 6000)
	user:delay(6000)
	user:monologue("\r\n\r\nBlack Heaven tipped over... and fell from the sky.")
	user:monologue("\r\nThe great airship crashed into the Scrapyard far below.", true)
	user:setVanish(false)
	core.go(user, F.warEnded)
end

part.enter["enter_350063006"] = function(user: User, _field: Field)
	if not inStory(user) then
		return
	end
	common.lock(user)
	user:setVanish(true)
	user:delay(800)
	user:monologue("\r\n\r\n07:20. The war was over.", true)
	user:monologue("\r\n\r\n                    Above Victoria Island", true)
	user:setVanish(false)
	core.go(user, F.lumiereProw)
end

part.enter["enter_350063007"] = function(user: User, _field: Field)
	if not inStory(user) then
		return
	end
	common.lock(user)
	user:setVanish(true)
	user:delay(2500)
	user:setVanish(false)
	core.go(user, F.lumiereDeck)
end

local function spawnLumiereCast(user: User)
	common.spawn(user, N.athenaActor, -1520, lumiereFloorY, true)
	common.spawn(user, N.claudineActor, -1580, lumiereFloorY, true)
	common.spawn(user, N.cygnus, -1760, lumiereFloorY)
	common.spawn(user, N.neinheartActor, -1840, lumiereFloorY)
	common.spawn(user, N.gupiActor, -1440, lumiereFloorY, true)
end

part.enter["enter_350063100"] = function(user: User, _field: Field)
	if not inStory(user) then
		return
	end
	if common.seen(user, K.teardrop) then
		core.go(user, F.edelsteinBright)
		return
	end
	spawnLumiereCast(user)
	local name = user.name
	common.talk(user)
	user:delay(1000)
	common.say(user, N.athena, 0, `#b{name}#k breathed in Gelimer's gas...`)
	common.say(user, N.claudine, 4, "Isn't there any way to cleanse it?")
	common.say(user, N.athena, 2, "Right now... there's nothing we can do.")
	common.say(user, N.dolpi, 2, "No... Captain! Our Captain fought harder than anyone!")
	common.say(user, N.gupi, 2, "Captain, wake up! You're tougher than all of us put together!")
	common.say(user, N.lepi, 2, "We never even got to say a proper goodbye...")
	common.say(user, N.cygnus, 0, `No. #b{name}#k will be all right.`)
	common.say(user, N.cygnus, 1, "No power can call back someone who has crossed over... but it isn't too late. They are still breathing.")
	common.act(user, N.cygnus, "stone")
	common.say(user, N.claudine, 0, "Is that... Shinsoo's Teardrop?")
	common.say(user, N.neinheart, 0, "Empress, that Seal Stone holds the power to restore all of Ereve.")
	common.say(user, N.neinheart, 1, "It is the last Seal Stone left in this world. You understand what using it would mean?")
	common.say(user, N.cygnus, 1, "The Seal Stones were made from people's wishes, to protect what they hold most dear.")
	common.say(user, N.cygnus, 2, `So what do we hold most dear? A #bSeal Stone#k... or #b{name}#k?`)
	common.say(user, N.neinheart, 0, "...As you wish, Empress.")
	common.act(user, N.cygnus, "heal")
	common.say(user, N.cygnus, 0, "Please stay with us. The world still needs you.")
	common.whiteFlash(user, 2500)
	common.say(user, N.lepi, 1, "It's... a miracle!")
	common.say(user, N.cygnus, 0, `This is nothing next to the miracles you have already worked. Isn't that right, #b{name}#k?`)
	common.done(user)
	common.markSeen(user, K.teardrop)
	core.go(user, F.edelsteinBright)
end

part.enter["enter_350063101"] = function(user: User, _field: Field)
	if not inStory(user) then
		return
	end
	common.talk(user)
	user:delay(800)
	common.plain(user, N.cutie, "Look, Teacher! The sky is getting brighter!")
	common.plain(user, N.elex, "Well... that could have ended far worse.")
	common.done(user)
	common.next(user, "ending")
end

local farewellQuests = { Q.athena, Q.claudine, Q.neinheart }

local function farewellsLeft(user: User): number
	local left = 0
	for _, id in farewellQuests do
		if user:questState(id) ~= 2 then
			left += 1
		end
	end
	return left
end

part.enter["enter_350063200"] = function(user: User, _field: Field)
	if not inStory(user) or user:questState(Q.cygnus) == 2 then
		return
	end
	if farewellsLeft(user) == 0 then
		user:message("Cygnus is waiting to see you off.")
		return
	end
	user:message("Say goodbye to Athena Pierce, Claudine and Neinheart, then speak with Cygnus.")
end

local function finishFarewell(user: User, quest: Quest)
	common.questDone(quest)
	core.exp(user, U.farewell)
end

part.quest[Q.athena] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		common.say(user, N.athena, 0, "Everyone is going home now, back to their own lives.")
		common.say(user, N.athena, 1, "I'll return to Henesys. Maple World will need more bowmen before long.")
		common.say(user, N.athena, 0, "I hope we all meet again, under brighter skies.")
		common.me(user, "I'll stop by the next time I'm in Henesys.")
		common.say(user, N.athena, 1, "Is that a promise? Elves never forget a promise, you know.")
		finishFarewell(user, quest)
	end,
}

part.quest[Q.claudine] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		common.say(user, N.claudine, 0, "The Black Wings are finished. Their leaders are gone, and Edelstein is one step from freedom.")
		common.me(user, "What will you do once your city is free?")
		common.say(user, N.claudine, 1, "Me? I've never really thought about it... Maybe I'll finally go on a date, like Irvin keeps telling me to.")
		common.say(user, N.claudine, 0, "I told Irvin how it ended. For Martini, and for Gelimer.")
		common.me(user, "What did he say?")
		common.say(user, N.claudine, 2, "Just 'Fitting.' Nothing else. I think he needs some time.")
		common.say(user, N.claudine, 1, "So... this is goodbye for now? Thank you. For everything.")
		finishFarewell(user, quest)
	end,
}

part.quest[Q.neinheart] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		common.say(user, N.neinheart, 0, `I'm relieved to see you safe, #b{user.name}#k.`)
		common.me(user, "You don't look very reliev-")
		common.say(user, N.neinheart, 1, "Nonsense. This is my relieved face.")
		common.say(user, N.neinheart, 0, "But you should know this. That Seal Stone was the last restraint on the #rBlack Mage#k. With it gone, he is truly free.")
		common.me(user, "Then I'm sor-")
		common.say(user, N.neinheart, 0, "Don't be. I agree with the Empress. We can't hide behind seals and barriers forever. We must end this, and for that we need you.")
		common.me(user, "Sounds like you'll just keep giving me orders.")
		common.say(user, N.neinheart, 1, "Ha ha... Perhaps I will.")
		finishFarewell(user, quest)
	end,
}

local function endAct(user: User)
	core.finishAct(user, common.number, S.ending)
	if inStory(user) and user.fieldId == F.farewellDeck then
		core.go(user, F.walkOff)
	end
end

part.quest[Q.cygnus] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			if common.actRunning(user) then
				endAct(user)
			end
			return
		end
		if farewellsLeft(user) > 0 then
			user:speaker(N.cygnus):sayOk("#face0#Please say goodbye to the others first. I'll be right here.", { boxChat = true, noEsc = true })
			return
		end
		common.say(user, N.cygnus, 0, "Are you leaving already? That's a shame.")
		common.say(user, N.cygnus, 1, "I'm glad the war is over... but it means we have to say goodbye again.")
		common.say(user, N.cygnus, 0, "Somehow I don't think this farewell will last long. Gelimer is gone, but the Black Mage is still out there.")
		common.say(user, N.cygnus, 2, "Whatever brings us together next time, I'll be glad to see you.")
		finishFarewell(user, quest)
		endAct(user)
	end,
}

part.enter["enter_350063201"] = function(user: User, _field: Field)
	if not inStory(user) then
		return
	end
	if common.actRunning(user) then
		user:message("Speak with Cygnus before you go.")
		return
	end
	common.talk(user)
	user:delay(1200)
	common.say(user, N.gupi, 0, "It was an honour fighting at your side, Captain.")
	common.say(user, N.dolpi, 2, "*Sniff*... *sob*...")
	common.say(user, N.gupi, 1, "Aw, don't cry, Dolpi.")
	common.say(user, N.lepi, 1, "Pull yourself together, brother.")
	common.say(user, N.dolpi, 2, "These were the best days of my life! I'll never forget you, Captain!")
	common.say(user, N.gupi, 0, "Well... take care.")
	common.say(user, N.cygnus, 0, `Take care, #b{user.name}#k.`)
	common.say(user, N.claudine, 0, "Until next time.")
	common.say(user, N.athena, 1, "I'm proud to have fought beside you.")
	common.done(user)
	core.go(user, F.credits)
end

local creditStills = { "ending1", "ending2", "ending3", "ending4", "ending5", "ending6" }
local creditStillMs = 3500

local function blackMage(user: User, text: string)
	common.plain(user, transparentSpeaker, `#r{text}#k`)
end

part.enter["enter_350063202"] = function(user: User, _field: Field)
	if not inStory(user) or common.actRunning(user) then
		return
	end
	common.lock(user)
	user:setVanish(true)
	user:delay(1000)
	for _, still in creditStills do
		core.still(user, still, creditStillMs)
		user:delay(creditStillMs)
	end
	user:monologue("\r\n\r\nEpic: Black Heaven", true)
	common.done(user)
	common.talk(user)
	user:blind(true, 255, 0, 0, 0, 800)
	user:delay(1200)
	common.portrait(user, N.arkarium, "Great master. Gelimer has met with utter defeat.")
	common.portrait(user, N.arkarium, "No surprise. He came to us wearing lies, and his ruin was sealed from the start.")
	blackMage(user, "The axis of fate has turned.")
	common.portrait(user, N.arkarium, "...Because of that #bfoolish hero#k?")
	blackMage(user, "A new adversary is born, cradling the Seal Stone.")
	common.portrait(user, N.arkarium, "Then I shall deal with them myself. However strong they are, none escape my schemes.")
	blackMage(user, "That one is not yours to face.")
	common.portrait(user, N.arkarium, "Then... you mean to leave it to... #rhim#k?")
	core.cinematic(user, "cookie_back", 6000)
	core.cinematic(user, "cookie_d1", 6000)
	user:delay(5000)
	common.done(user)
	user:blind(false, 0, 0, 0, 0, 0)
	user:setVanish(false)
	core.go(user, F.deepForest)
end

part.enter["enter_350063500"] = function(user: User, _field: Field)
	if not inStory(user) or common.actRunning(user) then
		if not user.isTester then
			core.go(user, core.hub)
		end
		return
	end
	common.spawn(user, youngOrchidActor, 300, forestFloorY, true)
	local francis = common.spawn(user, N.francisActor, -300, forestFloorY)
	common.talk(user)
	user:delay(1000)
	common.say(user, N.francis, 1, "Lady Orchid! Wait for me!")
	user.field:npcMove(francis, "right", 450, walkSpeed)
	user:delay(2000)
	common.say(user, N.francis, 0, "Phew... what a hike. Why come somewhere so damp and gloomy?")
	common.say(user, N.orchid, 0, "I have business with an old geezer who lives here.")
	common.say(user, N.orchid, 2, "And why are YOU still following me? The Black Wings are finished. You don't have to come.")
	common.say(user, N.francis, 0, "But... I want to.")
	common.say(user, N.orchid, 1, "Why?")
	common.say(user, N.francis, 2, "B-because I l-... l-lo... lo...")
	common.say(user, N.orchid, 2, "Oh, spit it out already!")
	common.say(user, N.francis, 1, "...Love... serving you! I love serving you, Lady Orchid!")
	common.say(user, N.orchid, 0, "You're hopeless. Do what you like. But you'll be treated like a servant, and I don't want to hear a single complaint!")
	common.say(user, N.francis, 1, "Yes, ma'am! So... who's this geezer we came to see?")
	common.spawn(user, N.guwaru, 600, forestFloorY, true)
	common.portrait(user, N.guwaru, "I knew you would come back to me one day, Orchid.")
	common.say(user, N.francis, 3, "Careful, Lady Orchid! It's a monster!")
	common.say(user, N.orchid, 0, "Relax. He looks frightful, but he's the king of all spirits.")
	common.portrait(user, N.guwaru, "Orchid, Spirit of Darkness. Why seek me out, after you gave up your form to live as a human?")
	common.say(user, N.orchid, 2, "I need power. Not the power the Black Mage gave me... the true power of the Spirit of Darkness.")
	common.fadeBlack(user, 1500)
	common.done(user)
	common.clearBlack(user, 0)
	core.go(user, core.hub)
end

part.quest[Q.memories] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state ~= 0 then
			return
		end
		if user:questState(core.actQuest(common.number)) ~= 2 then
			return
		end
		common.say(user, N.orchid, 0, "There you are. Tell this elf who really carried you out of Black Heaven.")
		common.say(user, N.athena, 0, `I'm the one who brought #b{user.name}#k onto the Lumiere, Orchid.`)
		common.say(user, N.orchid, 2, "Only for the last few steps! I hauled them across half the ship!")
		common.say(user, N.athena, 1, "Then let's ask. Who do you think saved you?")
		quest:forceStart()
	end,
	e = function(_npc: Npc, user: User, quest: Quest)
		if quest.state ~= 1 then
			return
		end
		local pick = core.choice(user, N.orchid, 0, "Well, who was it? Orchid or Athena Pierce?", {
			"Orchid carried me out.",
			"Athena Pierce saved me.",
		})
		local coupon = if pick == 0 then orchidCoupon else athenaCoupon
		if not user:canHold(coupon) then
			user:speaker(N.orchid):sayOk("#face0#Make room in your Use inventory first.", { boxChat = true, noEsc = true })
			return
		end
		if not user:exchange({ [coupon] = 1 }) then
			return
		end
		quest:forceComplete()
		if pick == 0 then
			core.sayLast(user, N.orchid, 2, "Hmph. Of course it was me. If you're ever too tired to walk, I suppose I can lend you an arm.")
		else
			core.sayLast(user, N.athena, 1, "Thank you. Whenever you're worn out, lean on me.")
		end
	end,
}

part.quest[Q.whereDidSheGo] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		common.plain(user, N.moco, "So that's the end of Black Heaven. Thank you for keeping Maple World safe. ...Hm? Something still on your mind?")
		common.plain(user, N.moco, "Ah, you're worried about #bOrchid#k. Don't be. Word is she went deep into Ellin Forest, with Francis trailing right behind her.")
		common.questDone(quest)
	end,
}

local function teachMount(skill: number): (Npc, User, Item) -> ()
	return function(npc: Npc, user: User, item: Item)
		if not user:hasItem(item.id) then
			return
		end
		if not user:teachSkillFor(skill, 1, mountDays) then
			npc:sayOk("The support mount could not be learned right now.")
			return
		end
		user:removeItem(item.id, 1)
		npc:sayOk(`You learned #b#q{skill}##k. It lasts for {mountDays} days.`)
	end
end

part.item[orchidCoupon] = teachMount(orchidMountSkill)
part.item[athenaCoupon] = teachMount(athenaMountSkill)

part.item[medalOfHonor] = function(npc: Npc, user: User, item: Item)
	if not user:hasItem(item.id) then
		return
	end
	if not user:removeItem(item.id, 1) then
		return
	end
	user:addHonorExp(medalHonorExp)
	npc:sayOk(`The medal glows and fades. You gained #b{medalHonorExp}#k Honor EXP.`)
end

part.item[expPack] = function(_npc: Npc, user: User, _item: Item)
	user:gainExp(core.expUnit(user.level) * expPackUnits, true)
end

local papers: { [number]: { string } } = {
	[2433402] = {
		"#eGelimer's Research Diary, page 1#n\r\n\r\nSubject L. reacts to pain with something resembling grief. Fascinating. Grief is inefficient. It will be removed.",
		"The spirit's power exceeds every estimate. Bound to the Core, it could keep Black Heaven aloft for a century. Orchid must never learn the full schematics.",
	},
	[2433403] = {
		"#eGelimer's Research Diary, page 2#n\r\n\r\nMemory resets: 117. The subject still whispers one name between cycles. Raise the voltage.",
		"Xenoroid production is on schedule. I have stripped every survival instinct from the line. A weapon that fears death is a weapon that hesitates.",
	},
	[2433404] = {
		"#eGelimer's Research Diary, page 3#n\r\n\r\nThe Retoxin compound is complete. It does not kill. It empties. What remains will obey anyone, which is to say, me.",
		"Once the bombs fall, humanity's crude emotions will go with them. History will call it evolution. I will call it Tuesday.",
	},
	[2433408] = {
		"#eA note between the Black Wing bosses#n\r\n\r\nThe Lumiere left port two days early. Someone in Ereve is talking. Find them before Neinheart finds us.",
	},
	[2433409] = {
		"#eA note between the Black Wing bosses#n\r\n\r\nGelimer wants another shipment of scrap from Verne Mine. Nobody asks what he builds with it. I'd rather not know.",
	},
	[2433410] = {
		"#eA note between the Black Wing bosses#n\r\n\r\nLady Orchid has stopped visiting the Core. The men say she cannot bear to look at it. Keep that out of Gelimer's ears.",
	},
	[2433411] = {
		"#eA note between the Black Wing bosses#n\r\n\r\nIf Black Heaven falls, take the east hatch and do not look back. Gelimer has never once planned an escape for anyone but himself.",
	},
}

for itemId, pages in papers do
	part.item[itemId] = function(npc: Npc, _user: User, _item: Item)
		for index, page in pages do
			if index < #pages then
				npc:sayNext(page, { noEsc = false })
			else
				npc:sayOk(page)
			end
		end
	end
end

return part
