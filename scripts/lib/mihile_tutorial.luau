--!strict
-- The Mihile tutorial in Limbert's General Store: 913070000-913070071, quests 20030-20036
local direction = require("lib/direction")
local mihile = require("lib/mihile")

local tutorial = {}

local kNotStarted = mihile.kNotStarted
local kStarted = mihile.kStarted
local kCompleted = mihile.kCompleted

local field = {
	store = 913070000,
	shelf = 913070001,
	attic = 913070010,
	mess = 913070002,
	backDoor = 913070003,
	yard = 913070020,
	guests = 913070004,
	backYard = 913070050,
	knighting = 913070071,
}
tutorial.field = field

local quest = {
	strangeMan = 20030,
	manualLabor = 20031,
	moppingUp = 20032,
	treadCarefully = 20033,
	unfamiliarGuests = 20034,
	finalTest = 20035,
	knightOfLight = 20036,
}
tutorial.quest = quest

local npc = {
	neinheart = 1106000,
	cygnus = 1106001,
	limbert = 1106002,
	yardNeinheart = 1106003,
}

local mob = {
	assailant = 9001050,
	bigby = 9001051,
}

local item = {
	potionBox = 4033194,
	envelope = 4033195,
	egg = 4033196,
	redPotion = 2001500,
	bluePotion = 2001503,
	sword = 1302077,
	robe = 1052444,
}

-- Two levels per act from level 2, so 20036 ends on the job level 10
local level = {
	strangeMan = 2,
	manualLabor = 4,
	moppingUp = 6,
	treadCarefully = 8,
	knightOfLight = 10,
}

-- Quest.wz Check 20033 and 20035 counts
local kEggsNeeded = 10
local kNestsKey = "nests"
local kAssailantsNeeded = 10
-- quest_progress.cc keeps each demand mob's kills as 3 digits
local kMobCountDigits = 3
local kSharedInstance = 0

-- The leash of the Dog House 1301000 in 913070020
local bigbySpawn = { x = 229, y = 65 }
-- On the yard's ground, left of where the user stops at portal_002
local assailantSpawn = { x = 200, y = 50 }

local balloonPath = "Effect/Direction7.img/effect/tuto/step0/"
local soulPath = "Effect/Direction7.img/effect/tuto/soul/0"
local firstJobScene = "Effect/Direction7.img/mikhail/1st_Job"

-- Fields with one-shot content: each player gets a private copy
local soloEvents: { [number]: string } = {
	[field.store] = "mihile_tutorial_store",
	[field.shelf] = "mihile_tutorial_store",
	[field.attic] = "mihile_tutorial_store",
	[field.mess] = "mihile_tutorial_store",
	[field.backDoor] = "mihile_tutorial_store",
	[field.guests] = "mihile_tutorial_store",
	[field.yard] = "mihile_tutorial_yard",
	[field.backYard] = "mihile_tutorial_back_yard",
}

-- The step each field belongs to: the attic and the yard are side rooms
local stepOf: { [number]: number } = {
	[field.store] = field.store,
	[field.shelf] = field.shelf,
	[field.attic] = field.shelf,
	[field.mess] = field.mess,
	[field.backDoor] = field.backDoor,
	[field.yard] = field.backDoor,
	[field.guests] = field.guests,
	[field.backYard] = field.backYard,
}

tutorial.storeFields = { field.store, field.shelf, field.attic, field.mess, field.backDoor, field.guests }

local function state(user: User, id: number): number
	return user:questState(id)
end

local function me(text: string): direction.Line
	return { player = true, text = text }
end

local function by(speaker: number, text: string): direction.Line
	return { speaker = speaker, text = text }
end

local function kills(user: User, questId: number): number
	return tonumber(string.sub(user:quest(questId).record, 1, kMobCountDigits)) or 0
end

local function reachLevel(user: User, target: number)
	if user.level < target then
		user:gainExp(user:expToLevel(target))
	end
end

local function balloon(user: User, index: number, durationMs: number)
	direction.balloon(user, `{balloonPath}{index}`, durationMs)
end

local function inCopy(user: User): boolean
	return user.instanceId ~= kSharedInstance
end

-- A Mihile who has not been knighted yet
function tutorial.inTutorial(user: User): boolean
	return mihile.isMihile(user) and state(user, quest.knightOfLight) ~= kCompleted
end

-- The step the quest state belongs to, nil once 20036 is done
local function home(user: User): number?
	if state(user, quest.strangeMan) ~= kCompleted then
		return field.store
	elseif state(user, quest.manualLabor) ~= kCompleted then
		return field.shelf
	elseif state(user, quest.moppingUp) ~= kCompleted then
		return field.mess
	elseif state(user, quest.treadCarefully) ~= kCompleted then
		return field.backDoor
	elseif state(user, quest.unfamiliarGuests) == kNotStarted then
		return field.guests
	elseif state(user, quest.knightOfLight) ~= kCompleted then
		return field.backYard
	end
	return nil
end

-- Into the field: a warp inside the user's copy, else a fresh copy of its event
local function enter(user: User, fieldId: number)
	local event = soloEvents[fieldId]
	if event ~= nil and not (inCopy(user) and soloEvents[user.fieldId] == event) then
		user:createInstance(event, fieldId)
	end
	user:warp(fieldId)
end

local function enterCopy(user: User)
	local event = soloEvents[user.fieldId]
	if event ~= nil and not inCopy(user) then
		user:createInstance(event, user.fieldId)
	end
end

-- Keeps a tutorial Mihile on its step, in its own copy. True when this field is the step
function tutorial.enterStep(user: User): boolean
	if not tutorial.inTutorial(user) then
		return false
	end
	local target = home(user)
	if target == nil then
		return false
	end
	if stepOf[user.fieldId] ~= target then
		enter(user, target)
	end
	enterCopy(user)
	return true
end

-- An up-key exit: on into fieldId while it is the user's step, else back to the step
function tutorial.exit(user: User, fieldId: number)
	if not tutorial.inTutorial(user) then
		user:warp(fieldId)
	end
	local target = home(user)
	if target == nil then
		return
	end
	if stepOf[fieldId] == target then
		enter(user, fieldId)
	end
	if stepOf[user.fieldId] ~= target then
		enter(user, target)
	end
end

-- map_913070000: Month 3, Day 4, the walk toward the strange man
function tutorial.storeScene(user: User)
	if not tutorial.enterStep(user) or user.fieldId ~= field.store then
		return
	end
	local strangeMan = user:quest(quest.strangeMan)
	if strangeMan.state == kNotStarted then
		strangeMan:forceStart()
	end
	direction.begin(user, { lock = false })
	user:message("Mr. Limbert's General Store")
	user:delay(500)
	user:message("Month 3, Day 4")
	user:delay(1000)
	balloon(user, 0, 2000)
	user:delay(2000)
	balloon(user, 1, 2000)
	user:delay(2000)
	balloon(user, 2, 3000)
	user:delay(3000)
	user:forcedInput("left")
end

-- portal_000: a pause halfway down the aisle, the scene's own walk
function tutorial.storeAisle(user: User)
	if not tutorial.inTutorial(user) or not inCopy(user) or state(user, quest.strangeMan) ~= kStarted then
		return
	end
	user:forcedInput("none")
	balloon(user, 3, 3000)
	user:delay(3000)
	user:forcedInput("left")
end

-- portal_001 continues the field's scene, tuto_nineHeart starts its own
function tutorial.meetNeinheart(user: User, entry: boolean)
	local strangeMan = user:quest(quest.strangeMan)
	if strangeMan.state == kCompleted then
		return
	end
	if entry then
		direction.begin(user, { lock = false })
	end
	user:forcedInput("none")
	direction.talk(user, {
		me("Do you have something to say to me?"),
		by(npc.neinheart, "What is your name?"),
		me("I don't have one. Just call me #bKiddo#k. That's what the old man calls me."),
		by(npc.neinheart, "Is he your grandpa? Where are your parents?"),
		me("I don't have any family. I just work here.#b\r\n(What's with all the questions?)#k\r\nLook, I have to get back to work before the old man comes back..."),
		by(npc.neinheart, "Do you know the name Chromile? The Knight of Light?"),
		me("Nope, never heard of the guy...#b\r\n(Why does that name sound familiar?)#k"),
		by(npc.limbert, "#eYou little brat!\r\nI told you to move boxes, not chat up my customers!#n"),
		me("I was just about to clean it up...\r\nSorry, I gotta do what he says..."),
	})
	if strangeMan.state == kNotStarted then
		strangeMan:forceStart()
	end
	strangeMan:completeWithoutAct()
	reachLevel(user, level.strangeMan)
	balloon(user, 4, 2000)
	user:delay(2000)
	direction.talk(user, {
		me("H-hey! Where did he go?!\r\nUgh, who cares?! I gotta get that stuff out of here before Limbert starts raising a ruckus again..."),
	})
	user:forcedInput("right")
	user:delay(800)
	direction.finish(user)
	enter(user, field.shelf)
end

-- portal_001 also leads on once the talk is done
function tutorial.storeExit(user: User)
	if not tutorial.inTutorial(user) then
		return
	end
	if not inCopy(user) then
		enterCopy(user)
	end
	if state(user, quest.strangeMan) == kCompleted then
		local target = home(user)
		if target ~= nil then
			enter(user, target)
		end
		return
	end
	tutorial.meetNeinheart(user, false)
end

-- map_913070001: Month 3, Day 7, until Limbert's first chore is taken
function tutorial.shelfScene(user: User)
	if not tutorial.enterStep(user) or user.fieldId ~= field.shelf then
		return
	end
	if state(user, quest.manualLabor) ~= kNotStarted then
		return
	end
	user:message("Mr. Limbert's General Store")
	user:message("Month 3, Day 7")
	user:progressMessage("Click on the lightbulb to start the quest. Quest Status Hotkey [Q] / Secondary Key [J]")
end

-- map_913070002 (913070002 and 913070003): Month 3, Day 8
function tutorial.messScene(user: User)
	if not tutorial.enterStep(user) then
		return
	end
	if user.fieldId == field.mess and state(user, quest.moppingUp) == kNotStarted then
		user:message("Mr. Limbert's General Store")
		user:message("Month 3, Day 8")
	end
end

-- Bigby breaks loose once the 10th egg is out of the coop
local function releaseBigby(user: User)
	if user.fieldId ~= field.yard or not inCopy(user) or state(user, quest.treadCarefully) ~= kStarted then
		return
	end
	if kills(user, quest.treadCarefully) > 0 or user.field:mobCount(mob.bigby) > 0 then
		return
	end
	user:message("Bigby's leash has torn into two.")
	user.field:spawnMobs(mob.bigby, bigbySpawn.x, bigbySpawn.y)
end

-- map_913070020: a user back in a fresh yard with every egg still meets Bigby
function tutorial.yardScene(user: User)
	if not tutorial.enterStep(user) or user.fieldId ~= field.yard then
		return
	end
	if state(user, quest.treadCarefully) == kStarted then
		user:quest(quest.treadCarefully):setEx(kNestsKey, "0")
	end
	if user:itemCount(item.egg) >= kEggsNeeded then
		releaseBigby(user)
	end
end

-- mihailItem00: a Chicken Nest 1302001 gives up one egg
function tutorial.breakNest(user: User, nest: Reactor)
	if user.fieldId ~= field.yard or not tutorial.inTutorial(user) or state(user, quest.treadCarefully) ~= kStarted then
		return
	end
	local record = user:quest(quest.treadCarefully)
	local broken = (tonumber(record:getEx(kNestsKey)) or 0) + 1
	record:setEx(kNestsKey, tostring(broken))
	local held = user:itemCount(item.egg)
	if held < kEggsNeeded then
		nest:dropItem(item.egg)
	end
	-- A reactor script cannot reach instance.state: QuestEx counts this copy's nests
	if broken >= kEggsNeeded or held + 1 >= kEggsNeeded then
		releaseBigby(user)
	end
end

-- map_913070004: Month 3, Day 11, the noise in the back yard
function tutorial.guestsScene(user: User)
	if not tutorial.enterStep(user) or user.fieldId ~= field.guests then
		return
	end
	if state(user, quest.unfamiliarGuests) ~= kNotStarted then
		return
	end
	-- LP 600 alone: under the LP 599 lock the forced input would not move the avatar
	direction.begin(user, { lock = false })
	user:message("Mr. Limbert's General Store")
	user:message("Month 3, Day 11")
	user:forcedInput("right")
	user:delay(1000)
	user:forcedInput("left")
	user:delay(1000)
	balloon(user, 5, 2000)
	user:delay(2000)
	user:forcedInput("right")
	user:delay(500)
	user:forcedInput("none")
	balloon(user, 6, 2000)
	user:delay(1000)
	balloon(user, 4, 2000)
	user:delay(1000)
	balloon(user, 7, 2000)
	user:delay(2000)
	balloon(user, 8, 2000)
	user:delay(1000)
	user:message("Someone suspicious is in the back yard...")
	direction.finish(user)
	user:quest(quest.unfamiliarGuests):forceStart()
end

local function spawnAssailants(user: User)
	if user.fieldId ~= field.backYard or not inCopy(user) or state(user, quest.finalTest) ~= kStarted then
		return
	end
	local missing = kAssailantsNeeded - kills(user, quest.finalTest)
	if missing <= 0 or user.field:mobCount(mob.assailant) > 0 then
		return
	end
	user.field:spawnMobs(mob.assailant, assailantSpawn.x, assailantSpawn.y, missing)
end

-- q20035e on the client's auto complete (CP 253 mode 2), and the yard's recovery
function tutorial.passFinalTest(user: User, finalTest: Quest): boolean
	if finalTest.state ~= kStarted or not finalTest:canComplete() then
		return false
	end
	if user.fieldId == field.backYard then
		user.field:removeMobs(mob.assailant)
	end
	if not finalTest:complete() then
		return false
	end
	user:message("Well, you passed Neinheart's test. Now talk to Cygnus.")
	return true
end

-- map_913070050: the walk toward the girl, or the test's Assailants after a relog
function tutorial.backYardScene(user: User)
	if not tutorial.enterStep(user) or user.fieldId ~= field.backYard then
		return
	end
	if state(user, quest.unfamiliarGuests) == kStarted then
		direction.begin(user, { lock = false })
		user:message("General Store Yard")
		user:forcedInput("right")
		balloon(user, 4, 2000)
		user:delay(2000)
		user:forcedInput("none")
		direction.talk(user, { me("Huh? Who's that girl?") })
		user:forcedInput("right")
		return
	end
	local finalTest = user:quest(quest.finalTest)
	if finalTest.state == kStarted and not tutorial.passFinalTest(user, finalTest) then
		spawnAssailants(user)
	end
end

-- portal_002 continues the yard's scene, Cygnus and Neinheart start their own
function tutorial.meetCygnus(user: User, entry: boolean)
	local guests = user:quest(quest.unfamiliarGuests)
	if not tutorial.inTutorial(user) or guests.state ~= kStarted then
		return
	end
	if entry then
		direction.begin(user, { lock = false })
	end
	user:forcedInput("none")
	direction.talk(user, {
		me("Who are you? Are you lost?"),
		by(npc.cygnus, "I have sought after you for some time, and now you stand before me. The warrior with the destiny of light."),
		me("What are you talking about?"),
		by(npc.yardNeinheart, "Mind your manners, peon! This is the Empress!"),
		me("You're the guy from before! What's going on here? That guy you talked about, Chromile... I found a letter from him in the attic. Is that Limbert's real name or something?"),
		by(npc.cygnus, "Chromile and Mr. Limbert have no connection, save you. Chromile... is your father."),
		me("My father left me here when I was little. He abandoned me to this old chicken-keeper."),
		by(npc.cygnus, "He did not abandon you. Your father left you here after your mother passed away to save your life. His path was not one you could follow..."),
		me("Save me? He didn't save me. He left me to be a slave in this shack. He didn't even give me a name! And now I find out I've been here waiting for a father that'll never return..."),
		by(npc.cygnus, "Only the darkest night can produce a brilliant sunrise. Put aside your anger and come with me. You will find the light you seek."),
		by(npc.yardNeinheart, "Empress, I do not have faith in this boy. We know nothing about him. I don't think he is fit to be the knight of light."),
		by(npc.cygnus, "Dear Neinheart, I should have known better than to assume you would trust in faith. Go ahead and test him, but be gentle."),
		me("Wait, what?"),
	})
	user:delay(1000)
	if not guests:forceComplete() then
		log(`mihile_tutorial: 20034 not completed for {user.id}`)
	end
	if user:quest(quest.finalTest):forceStart() then
		spawnAssailants(user)
	else
		log(`mihile_tutorial: 20035 not started for {user.id}`)
	end
	direction.finish(user)
end

-- portal_002: in the shared yard it first moves the user into its copy
function tutorial.yardMeeting(user: User)
	if not tutorial.inTutorial(user) then
		return
	end
	enterCopy(user)
	tutorial.meetCygnus(user, false)
end

-- Limbert's chores, each with its Say.img start and stop lines
type Chore = {
	id: number,
	offer: string,
	accepted: string,
	declined: string,
	stop: string,
}

local chores: { Chore } = {
	{
		id = quest.manualLabor,
		offer = "Get over here, kid! Ya left the shelf empty. What am I gonna sell off an empty shelf, huh?! Hurry up and get the #b#epotion box outta the attic.#k#n \r\nI swear your lazy hide is gonna drive me outta business one of these days...",
		accepted = "GET A MOVE ON!",
		declined = "What did you say, you little hoodlum? You wanna go back to being hungry at the orphanage?!",
		stop = "Where's the #e#bpotion box you were supposed to bring from the attic#n#k?! I told you to stock that shelf! I won't tolerate your lazy smart-mouthing!",
	},
	{
		id = quest.moppingUp,
		offer = "Hey, hey, hey! What is this, huh? Why's the store's a mess and you're just standing around again. You'll get to cleaning if you want dinner tonight!",
		accepted = "You see them? They're gonna take over the whole store at this rate! I see #b#e5#n#k #b#eGarbage Piles#k#n.\r\nI want them all gone!",
		declined = "You don't want to clean? Then you can GET OUT!",
		stop = "You see them? They're gonna take over the whole store at this rate! I see #b#e5#n#k #b#eGarbage Piles#k#n.\r\nI want them all gone!",
	},
	{
		id = quest.treadCarefully,
		offer = "You forgot the eggs again! You have to get them every day, numbskull! Get into that back yard and bring back 10 eggs from the chicken coop before I decide to use that wooden head of yours for the fireplace!",
		accepted = "Don't you dare lay a finger on old Bigby while you're out there. He's been a little cantankerous, but you're just gonna have to deal with it.",
		declined = "You sure don't like having a nice roof over your head, do you?",
		stop = "Stop slacking off! Get me 10 eggs outta that chicken coop in the back yard before I fry YOU up!",
	},
}

local function chore(id: number): Chore
	for _, entry in chores do
		if entry.id == id then
			return entry
		end
	end
	error(`no chore {id}`)
end

-- The act's items in one exchange; false, with the line said, when they do not fit
local function payChore(speaker: Npc, user: User, items: { [number]: number }, tab: string): boolean
	if user:exchange(items) then
		return true
	end
	speaker:sayOk(`Make room in your {tab} inventory first, then talk to me again.`)
	return false
end

-- q20031e: the letter from Chromile, then the small shining light
function tutorial.finishManualLabor(speaker: Npc, user: User, labor: Quest)
	if labor.state ~= kStarted or not labor:canComplete() then
		speaker:sayOk(chore(quest.manualLabor).stop)
		return
	end
	speaker:askMenuText("That sure took you long enough. \r\n#L0##bUm... I found a letter in the attic. It wasn't opened... It's from some guy named Chromile.#l\r\n#k")
	speaker:sayNext("What?! Who said you could touch that?!")
	speaker:sayOk("Don't you ever touch my stuff without my permission again. I'll have the police down here in an instant, I can tell you that! Now get outta my sight!")
	local items = {
		[item.potionBox] = -1,
		[item.envelope] = -1,
		[item.redPotion] = 10,
		[item.bluePotion] = 10,
	}
	if not payChore(speaker, user, items, "Use") then
		return
	end
	labor:completeWithoutAct()
	reachLevel(user, level.manualLabor)
	direction.begin(user, { lock = false })
	direction.talk(user, { me("Another great day with the old man..."), me("Huh? What's that?") })
	direction.balloon(user, soulPath, 4000)
	user:delay(5000)
	direction.talk(user, { me("It was like... a small shining light...") })
	direction.finish(user)
	enter(user, field.mess)
end

-- q20032e: the Garbage Piles are gone
function tutorial.finishMoppingUp(speaker: Npc, user: User, mopping: Quest)
	if mopping.state ~= kStarted or not mopping:canComplete() then
		speaker:sayOk(chore(quest.moppingUp).stop)
		return
	end
	speaker:sayOk("Are you done cleaning yet? I suppose it looks moderately presentable in here. What are you looking at? Go organize the shelves!")
	if not payChore(speaker, user, { [item.redPotion] = 20, [item.bluePotion] = 20 }, "Use") then
		return
	end
	mopping:completeWithoutAct()
	reachLevel(user, level.moppingUp)
	enter(user, field.backDoor)
end

-- q20033e: ten eggs, and the news about Bigby
function tutorial.finishTreadCarefully(speaker: Npc, user: User, eggs: Quest)
	if eggs.state ~= kStarted or not eggs:canComplete() then
		speaker:sayOk(chore(quest.treadCarefully).stop)
		return
	end
	speaker:askMenuText("Where's the eggs? I told you to get eggs. If you broke them... Wait a second, what happened to you?\r\n#b#L0#Uh, well, you know how you told me not to mess with Bigby? Well... I kinda... He got out.#l#k")
	speaker:sayOk("What?!! I swear to every deity I can think of, you will starve to death if that dog is not in my yard by dinnertime.")
	local items = {
		[item.egg] = -kEggsNeeded,
		[item.redPotion] = 30,
		[item.bluePotion] = 30,
	}
	if not payChore(speaker, user, items, "Use") then
		return
	end
	eggs:completeWithoutAct()
	reachLevel(user, level.treadCarefully)
	enter(user, field.guests)
end

local finishers: { [number]: (Npc, User, Quest) -> () } = {
	[quest.manualLabor] = tutorial.finishManualLabor,
	[quest.moppingUp] = tutorial.finishMoppingUp,
	[quest.treadCarefully] = tutorial.finishTreadCarefully,
}

-- Limbert 1106002: offers and ends his chores without the bulb
function tutorial.limbert(speaker: Npc, user: User)
	if not tutorial.inTutorial(user) then
		speaker:sayOk("What're you lookin' at? Buy somethin' or get outta my store!")
		return
	end
	for _, entry in chores do
		local q = user:quest(entry.id)
		if q.state == kStarted then
			finishers[entry.id](speaker, user, q)
			return
		end
		if q.state == kNotStarted then
			if not q:canStart() then
				break
			end
			if not speaker:askAccept(entry.offer) then
				speaker:sayOk(entry.declined)
				return
			end
			if not q:start() then
				speaker:sayOk(entry.declined)
				return
			end
			speaker:sayOk(entry.accepted)
			return
		end
	end
	local target = home(user)
	speaker:sayOk("What're you still standin' around for? Get back to work!")
	if target ~= nil and stepOf[user.fieldId] ~= target then
		enter(user, target)
	end
end

-- mihail_potionBox (1106004): the box and the letter under it
function tutorial.potionBox(speaker: Npc, user: User)
	local missing: { [number]: number } = {}
	local count = 0
	for _, id in { item.potionBox, item.envelope } do
		if not user:hasItem(id) then
			missing[id] = 1
			count += 1
		end
	end
	if state(user, quest.manualLabor) ~= kStarted or count == 0 then
		speaker:sayOk("I'd better get back downstairs with the potion box before old-man Limbert's heart finally explodes with rage.")
		return
	end
	if not speaker:askYesNo("All these potions are disgusting! Should we even be selling them?\r\nTake the Potion Box?") then
		speaker:sayOk("This has gotta be the box...")
		return
	end
	if not user:exchange(missing) then
		speaker:sayOk("Make room in your Etc inventory first.")
		return
	end
	speaker:sayOk("Is this a letter? Must be held together by all the dust...\r\nFrom 'Chromile'... It doesn't say who it's for... Maybe Limbert will want it.")
end

local function knightGear(): { [number]: number }
	return { [item.sword] = 1, [mihile.medal.first] = 1, [item.robe] = 1 }
end

-- q20036s (Cygnus 1106001): the name Mihile and the 1st job
function tutorial.knightOfLight(speaker: Npc, user: User, knight: Quest)
	if knight.state ~= kNotStarted or state(user, quest.finalTest) ~= kCompleted then
		return
	end
	speaker:sayNext("Do you see, Neinheart? This child must be the descendant of the Knight of Light.")
	speaker:speaker(npc.yardNeinheart):sayNext("I suppose the Empress is correct. You will have to learn the ways of a true knight, shopkeep. Your skills with a broom won't get you far on the battlefield.")
	speaker:sayNext("My father was the Knight of Light? What does that even mean? I'm just an ordinary kid...", { playerSpeaks = true })
	if not speaker:askAccept("The choice is yours. Listen to your heart. The voice of destiny will guide you down the correct path. For the good of your own soul, and the good of the world...\r\nWill you come with me?") then
		speaker:sayOk("Why are you refusing destiny?")
		return
	end
	local roomLine = "Make room for 3 items in your Equip inventory first. I have something for you."
	if not user:canExchange(knightGear()) then
		speaker:sayOk(roomLine)
		return
	end
	speaker:sayOk("You need a name. How about... #b#e'Mihile'#k#n? It means 'Born of Light'. I think it will suit you well, in the end. Let us go to Ereve. A brilliant new life awaits you.")
	if not user:canExchange(knightGear()) then
		speaker:sayOk(roomLine)
		return
	end
	if not knight:start() then
		speaker:sayOk("Come back when you are ready.")
		return
	end
	knight:completeWithoutAct()
	reachLevel(user, level.knightOfLight)
	user:exchange(knightGear())
	if not user:setJob(mihile.job.first) then
		log(`mihile_tutorial: setJob {mihile.job.first} refused for {user.id}`)
	end
	if not user:wearNewEquip(mihile.shield.first) then
		log(`mihile_tutorial: Soul Shield {mihile.shield.first} not worn for {user.id}`)
	end
	user:warp(field.knighting)
end

-- Cygnus 1106001 in the back yard, without the bulb
function tutorial.cygnus(speaker: Npc, user: User)
	if tutorial.inTutorial(user) and state(user, quest.unfamiliarGuests) == kStarted then
		enterCopy(user)
		tutorial.meetCygnus(user, true)
		return
	end
	local knight = user:quest(quest.knightOfLight)
	if tutorial.inTutorial(user) and knight.state == kNotStarted and state(user, quest.finalTest) == kCompleted then
		tutorial.knightOfLight(speaker, user, knight)
		return
	end
	speaker:sayOk("May the light guide your path.")
end

-- Neinheart 1106003 in the back yard
function tutorial.yardNeinheart(speaker: Npc, user: User)
	if tutorial.inTutorial(user) and state(user, quest.unfamiliarGuests) == kStarted then
		enterCopy(user)
		tutorial.meetCygnus(user, true)
		return
	end
	if tutorial.inTutorial(user) and state(user, quest.finalTest) == kCompleted then
		speaker:sayOk("The Empress wishes to speak with you. Do not keep her waiting.")
		return
	end
	speaker:sayOk("Mind your manners in the presence of the Empress.")
end

-- tuto_nineHeart (1106000): the strange man's talk again, the way on if it never played
function tutorial.storeNeinheart(speaker: Npc, user: User)
	if tutorial.inTutorial(user) and state(user, quest.strangeMan) ~= kCompleted then
		tutorial.meetNeinheart(user, true)
		return
	end
	speaker:sayOk("...")
end

-- mihail_direc (913070071): the knighting, then the effect moves the client to Ereve
function tutorial.knighting(user: User)
	if not user:showReservedEffect(firstJobScene) then
		user:warp(mihile.field.ereve)
	end
end

return tutorial
