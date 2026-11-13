--!strict
-- The Citizen line every Resistance class shares: the tutorial, Edelstein, the HQ, the advancement fields and medals
local direction = require("lib/direction")

local resistance = {}

resistance.kNotStarted = 0
resistance.kStarted = 1
resistance.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
resistance.kSharedInstance = 0
-- QR 23007 keys and QR 23006 hold this once their step is done
resistance.done = "1"

resistance.job = {
	citizen = 3000,
}

resistance.quest = {
	spillIt = 23000,
	kindergartenTeacher = 23001,
	policeOfficer = 23002,
	doctor = 23003,
	streetsweeper = 23004,
	mascot = 23005,
	-- QR 23006: "1" once Checky's Flier is on the board, the 23005 end demand
	flierPosted = 23006,
	-- QR 23007: the hide-and-seek (exp1-exp4, vel00, vat), completed by J
	tutorial = 23007,
	invitation = 23010,
	-- QR 23014: the field the invitation was used in, Item.wz returnMapQR
	invitationReturn = 23014,
	endOfTraining = 23060,
	secretProposition = 23946,
	purchasingADisguise = 23947,
}

resistance.field = {
	rockyMountain = 931000000,
	hideAndSeek = 931000001,
	laboratory = 931000010,
	laboratoryTalk = 931000011,
	laboratoryVat = 931000012,
	brokenVat = 931000013,
	roadOut = 931000020,
	jToTheRescue = 931000021,
	behindTheMine = 931000030,
	edelstein = 310000000,
	airField = 310000010,
	secretPlaza = 310010000,
	powerPlantSecurity = 310050100,
	powerPlantLobby = 310050000,
	securityLab3 = 310060220,
	secondJob = 931000100,
	thirdJob = 931000200,
	jaguarHabitat = 931000500,
}

-- Map.wz 310000000 portal 8, beside Ferdi
resistance.edelsteinArrival = "st00"

resistance.npc = {
	jun = 2159000,
	ulrika = 2159001,
	von = 2159002,
	cutie = 2159013,
	fattie = 2159014,
	vita = 2159006,
	vitaFree = 2159007,
	schiller = 2159008,
	j = 2159010,
	gelimerLab = 2159012,
	hollow = 2159011,
	ferdi = 2152000,
	elex = 2152001,
	brightonTown = 2152002,
	belleTown = 2152003,
	claudineTown = 2152004,
	checkyTown = 2152005,
	brighton = 2151001,
	belle = 2151002,
	claudine = 2151003,
	checky = 2151004,
	blackJack = 2151008,
	stephan = 2153000,
	gelimer = 2154009,
	schillerAirField = 2159100,
}

resistance.item = {
	invitation = 2031010,
	acorn = 2022712,
	flier = 4032783,
	blackWingsHat = 1003134,
	keyCard = 4032743,
}

resistance.mob = {
	schiller = 9001031,
	energyConductingDevice = 9001032,
	poisonGasGenerator = 9001035,
}

-- Special Training Beginner to Superior, given by the advancements (no Act gives them)
resistance.medal = {
	beginner = 1142242,
	intermediate = 1142243,
	graduate = 1142244,
	superior = 1142245,
}

-- scripts/event names of the advancement fields
resistance.event = {
	secondJob = "resistance_second_job",
	thirdJob = "resistance_third_job",
	fourthJob = "resistance_fourth_job",
}

-- Instance lengths: Schiller's air field, the Power Room, the cave to the lab
resistance.secondJobSeconds = 10 * 60
resistance.thirdJobSeconds = 20 * 60
resistance.fourthJobSeconds = 15 * 60

-- Quest.wz 23946 lvmin and 23947's endmeso: the Black Wings Hat
resistance.hatPrice = 100000

-- The Npc.wz 2159100 spot and the Schiller mob beside it in 931000100
resistance.schillerNpcX = 235
resistance.schillerMobX = 248
resistance.schillerY = -14

export type ResistanceClass = {
	name: string,
	firstJob: number,
	secondJob: number,
	thirdJob: number,
	fourthJob: number,
	instructor: number,
	pathQuest: number,
	secondJobCall: number,
	secondJobQuest: number,
	report: number,
	thirdJobCall: number,
	thirdJobQuest: number,
	fourthJobCall: number,
	rescueQuest: number,
	returnScroll: number,
	keyCardQuest: number,
	weaponQuest: number,
	surpassQuest: number,
	cave: number,
	jail: number,
	lab: number,
	jailInstructor: number,
}

-- One row per Citizen class, keyed by its 1st job; a new class only adds its row
resistance.classes = {
	[3200] = {
		name = "Battle Mage",
		firstJob = 3200,
		secondJob = 3210,
		thirdJob = 3211,
		fourthJob = 3212,
		instructor = 2151001,
		pathQuest = 23011,
		secondJobCall = 23020,
		secondJobQuest = 23023,
		report = 4032737,
		thirdJobCall = 23030,
		thirdJobQuest = 23033,
		fourthJobCall = 23040,
		rescueQuest = 23043,
		returnScroll = 4032740,
		keyCardQuest = 23046,
		weaponQuest = 23049,
		surpassQuest = 23052,
		cave = 931000300,
		jail = 931000310,
		lab = 931000320,
		jailInstructor = 2159110,
	},
	[3300] = {
		name = "Wild Hunter",
		firstJob = 3300,
		secondJob = 3310,
		thirdJob = 3311,
		fourthJob = 3312,
		instructor = 2151002,
		pathQuest = 23012,
		secondJobCall = 23021,
		secondJobQuest = 23024,
		report = 4032738,
		thirdJobCall = 23031,
		thirdJobQuest = 23034,
		fourthJobCall = 23041,
		rescueQuest = 23044,
		returnScroll = 4032741,
		keyCardQuest = 23047,
		weaponQuest = 23050,
		surpassQuest = 23053,
		cave = 931000301,
		jail = 931000311,
		lab = 931000321,
		jailInstructor = 2159111,
	},
	[3500] = {
		name = "Mechanic",
		firstJob = 3500,
		secondJob = 3510,
		thirdJob = 3511,
		fourthJob = 3512,
		instructor = 2151004,
		pathQuest = 23013,
		secondJobCall = 23022,
		secondJobQuest = 23025,
		report = 4032739,
		thirdJobCall = 23032,
		thirdJobQuest = 23035,
		fourthJobCall = 23042,
		rescueQuest = 23045,
		returnScroll = 4032742,
		keyCardQuest = 23048,
		weaponQuest = 23051,
		surpassQuest = 23054,
		cave = 931000302,
		jail = 931000312,
		lab = 931000322,
		jailInstructor = 2159112,
	},
} :: { [number]: ResistanceClass }

-- The row of a 1st to 4th job of a Citizen class, nil for anyone else
function resistance.classOf(job: number): ResistanceClass?
	return resistance.classes[job // 100 * 100]
end

-- Quest.wz 23011-23013: each 1st job path needs the other two not started
resistance.pathQuests = { 23011, 23012, 23013 }

-- True when the user started a path other than the given one
function resistance.otherPathStarted(user: User, pathQuest: number): boolean
	for _, questId in resistance.pathQuests do
		if questId ~= pathQuest and user:questState(questId) == resistance.kStarted then
			return true
		end
	end
	return false
end

function resistance.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == resistance.kStarted
end

function resistance.isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == resistance.kCompleted
end

-- A Citizen still in the hide-and-seek
function resistance.inTutorial(user: User): boolean
	return user.job == resistance.job.citizen and not resistance.isCompleted(user, resistance.quest.tutorial)
end

function resistance.tutorialKey(user: User, key: string): string
	return user:questEx(resistance.quest.tutorial, key)
end

function resistance.setTutorialKey(user: User, key: string, value: string)
	user:quest(resistance.quest.tutorial):setEx(key, value)
end

-- A line of a scene: the speaker's own text, the player's, or another NPC's
export type Line = string | { me: string?, npc: number?, text: string?, flip: boolean? }

local function say(npc: Npc, first: boolean, text: string, options: { playerSpeaks: boolean?, flip: boolean? }?)
	if first then
		npc:sayNext(text, options)
	else
		npc:sayNextPrev(text, options)
	end
end

-- Shows the lines in order through the NPC the conversation speaks as
function resistance.talk(npc: Npc, lines: { Line })
	for index, line in lines do
		local first = index == 1
		if type(line) == "string" then
			say(npc, first, line)
		elseif line.me ~= nil then
			say(npc, first, line.me, { playerSpeaks = true })
		elseif line.npc ~= nil and line.text ~= nil then
			say(npc:speaker(line.npc), first, line.text, { flip = line.flip })
		end
	end
end

-- A field script's private copy: moves the user into its own instance first
function resistance.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == resistance.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

-- Room for the medal and gifts, the quest completed, then the job, the medal and the gifts
function resistance.advance(npc: Npc, user: User, quest: Quest, job: number, medal: number, gifts: { [number]: number }?): boolean
	local items: { [number]: number } = { [medal] = 1 }
	if gifts ~= nil then
		for item, count in gifts do
			items[item] = count
		end
	end
	if not user:canExchange(items) then
		npc:sayOk("Make some room in your inventory first. I have something for you.")
		return false
	end
	if quest.state == resistance.kNotStarted and not quest:start() then
		return false
	end
	if quest.state == resistance.kStarted and not quest:complete() then
		npc:sayOk("You have not done everything I asked yet.")
		return false
	end
	-- A quest completed without its script (the plain act) still owes the job
	if quest.state ~= resistance.kCompleted then
		return false
	end
	user:setJob(job)
	user:exchange(items)
	return true
end

-- A quest with no end demand: started and completed in one step
function resistance.startAndComplete(quest: Quest)
	if quest.state == resistance.kNotStarted then
		quest:start()
	end
	if quest.state == resistance.kStarted then
		quest:complete()
	end
end

-- The medal title quests 29941-29945: their medal came with the advancement before
resistance.recordMedal = resistance.startAndComplete

-- A quest the bulb would start: the lines, the accept question, then the start
function resistance.offer(npc: Npc, quest: Quest, lines: { Line }, question: string, decline: string): boolean
	resistance.talk(npc, lines)
	if not npc:askAccept(question) then
		npc:sayOk(decline)
		return false
	end
	if quest.state == resistance.kNotStarted and not quest:start() then
		npc:sayOk("You cannot take this on right now.")
		return false
	end
	return quest.state == resistance.kStarted
end

-- A plain end whose act gives items: room first, then the quest window's own act
function resistance.finish(npc: Npc, user: User, quest: Quest, rewards: { [number]: number }, lines: { Line }, closing: string): boolean
	if not quest:canComplete() then
		return false
	end
	if not user:canExchange(rewards) then
		npc:sayOk("Make some room in your inventory first. I have something for you.")
		return true
	end
	resistance.talk(npc, lines)
	if not quest:complete() then
		npc:sayOk("Let's talk about this later.")
		return true
	end
	npc:sayOk(closing)
	return true
end

-- Ulrika's hide-and-seek at the tutor00 portal or her click: then the player is it
function resistance.hideAndSeek(npc: Npc, user: User)
	direction.begin(user, { lock = false })
	resistance.talk(npc, {
		"There you are, #h #! You're late. Get over here.",
		{ npc = resistance.npc.von, text = "What was the hold up? You scared or something?", flip = true },
		{ me = "Don't be ridiculous." },
		{ npc = resistance.npc.jun, text = "You're not s-s-scared at all? I am, a little b-b-bit... The grown-ups warned us never to venture into the #bVerne Mines#k... Plus, there are all those #rBlack Wings#k around, watching us, I just know it.", flip = true },
		{ npc = resistance.npc.von, text = "We snuck here, Jun. No one saw us. No one's watching us, okay? Come on, when else would we have ever gotten the chance to leave #bEdelstein#k? Don't be a chicken.", flip = true },
		{ npc = resistance.npc.jun, text = "But what if we get in trouble?", flip = true },
		"Jun, we're already here. If we're going to get in trouble, let's at least have some fun first. Let's play hide-and-seek!",
		{ me = "Hide and seek?" },
		{ npc = resistance.npc.von, text = "Ugh, la-ame.", flip = true },
		"Don't be a brat, Von. What? Are you scared to hide all by yourself in these big, bad caves? *snicker*\r\n#h #, since you were late, you're it. Count to 10 and then come find us. No peeking.",
	})
	direction.finish(user)
	user:warp(resistance.field.hideAndSeek, "st00")
end

-- The four hiders of 931000001: the QR 23007 key each one sets when found
resistance.hiderKeys = { "exp1", "exp2", "exp3", "exp4" }

function resistance.hidersFound(user: User): number
	local found = 0
	for _, key in resistance.hiderKeys do
		if resistance.tutorialKey(user, key) == resistance.done then
			found += 1
		end
	end
	return found
end

-- A hider's click: the EXP and the key the first time, the line after
function resistance.findHider(npc: Npc, user: User, key: string, exp: number, found: { Line }, again: string)
	if resistance.tutorialKey(user, key) == resistance.done then
		npc:sayOk(again)
		return
	end
	resistance.talk(npc, found)
	npc:sayOk(`{again}\r\n\r\n#fUI/UIWindow2.img/QuestIcon/8/0# {exp} exp`)
	resistance.setTutorialKey(user, key, resistance.done)
	user:gainExp(exp, true)
end

-- The Suspicious Hollow (2159011 or portal in00): the way on once all four are found
function resistance.peekIntoHollow(npc: Npc, user: User)
	if resistance.hidersFound(user) < #resistance.hiderKeys then
		npc:sayOk("#bFind your hiding friends before continuing.#k")
		return
	end
	if not npc:askYesNo("#b(What a suspicious hole. Maybe Von is hiding inside. Peek inside?)#k") then
		npc:sayOk("#b(Even Von wouldn't hide here, right?)#k")
		return
	end
	user:gainExp(35, true)
	user:warp(resistance.field.laboratory, "sp")
end

-- QR 23007 vel00: 1 after Vita's first words, 2 after her story
resistance.vitaKey = "vel00"
resistance.vitaCalled = "1"
resistance.vitaTold = "2"
-- QR 23007 vat: 1 once the vat's EXP was given
resistance.vatKey = "vat"

-- Vita's first words at the tutor00 portal or her first click, then the ClickVel arrow
function resistance.vitaCallsOut(npc: Npc, user: User)
	direction.begin(user, { lock = false })
	resistance.talk(npc, {
		"Stay back!",
		"How did you get here? This place is prohibited!",
		{ me = "Who's talking? Where are you?!" },
		"Look up.",
	})
	direction.finish(user)
	resistance.setTutorialKey(user, resistance.vitaKey, resistance.vitaCalled)
	user:showReservedEffect("Effect/Direction4.img/Resistance/ClickVel")
end

-- 931000011's scene, on entry or Gelimer's click: TalkInLab then moves the client to 931000012
function resistance.labTalk(user: User)
	local gelimer = user:speaker(resistance.npc.gelimerLab)
	direction.begin(user, { lock = false })
	resistance.talk(gelimer, {
		"The experiment is going well, quite well. The endless supply of Rue is certainly speeding things along. Joining the Black Wings was a wise decision, a wise decision indeed. Muahaha!",
		{ npc = resistance.npc.schiller, text = "I say, you have great foresight about these things." },
		"The android the Black Wings wanted will be completed soon. Oh yes, very soon. Then, the next stage will begin! I will conduct an experiment wilder than their wildest dreams!",
		{ npc = resistance.npc.schiller, text = "Pardon? The next stage?" },
		"Teeheehee, do you still not comprehend what I'm trying to create? Look around! Here's a clue: it's eons more interesting than a simple android. Eons more interesting.",
		{ npc = resistance.npc.schiller, text = "What?? All these test subjects... I say, sir, just what are you planning to do?" },
		"Now, now, you may not understand the grandness of my experiments. I don't expect you to. No, I don't expect you to. Just focus on your job and make sure none of the test subjects run away.",
		"Hey... Did you hear that?",
		{ npc = resistance.npc.schiller, text = "Huh? Well... Now that you mention it, I do hear something. Yes, I do hear something..." },
	})
	direction.finish(user)
	user:tremble(false, 500, 30)
	if not user:showReservedEffect("Effect/Direction4.img/Resistance/TalkInLab") then
		user:warp(resistance.field.laboratoryVat)
	end
end

-- 931000012's scene, on entry or Vita's click: the player hits her vat, then 931000013
function resistance.breakVat(user: User)
	local vita = user:speaker(resistance.npc.vita)
	direction.begin(user, { lock = false })
	resistance.talk(vita, {
		"Whew, something must have distracted them. Now's your chance. GO!",
		{ me = "But if I flee, you'll be left here alone..." },
		"Forget about me. You can't help me. Doctor Gelimer would realize right away if I'm missing, and then he'd summon the Black Wings to look for us. No, forget me and save yourself. Please!",
		{ me = "I can't just leave you here! And you shouldn't give up hope so easily!" },
		"But it IS hopeless. I'm stuck in here. But thank you for caring. It's been a long time since anyone's been kind to me. But now, hurry! You must go!",
	})
	if not vita:askYesNo("#b(Vita closes her eyes like she's given up. What should you do? How about trying to break open the vat?)#k") then
		vita:sayNext("#b(You tried to hit the vat with all your might, but your hand slipped!)#k")
	end
	direction.finish(user)
	if resistance.tutorialKey(user, resistance.vatKey) ~= resistance.done then
		resistance.setTutorialKey(user, resistance.vatKey, resistance.done)
		user:gainExp(60, true)
	end
	user:warp(resistance.field.brokenVat, "sp")
end

-- Schiller catches the children on the road (tutor00-02 or his click): HP halved, then J
function resistance.schillerCatches(npc: Npc, user: User)
	direction.begin(user, { lock = false })
	resistance.talk(npc, {
		"Little rats. I say, how DARE you try to escape this place?",
		{ me = "Shoot, we were spotted!" },
		"Now, now, children. Don't make this harder than it needs to be. Just walk towards me, nice and easy... Wait, you're not one of the test subjects. You're one of the townspeople, aren't you?",
		{ me = "That's right. I'm a resident of Edelstein, not a test subject. You can't boss ME around." },
		"Oh my, oh my. I told them to make sure the townspeople kept their kids away from the mines... Alas, it's too late now. I can't allow you to tell anyone about this laboratory, so I guess you'll just have to stay here and...help with the experiments. *snicker*",
		{ me = "Hmph. Big words, but let's see if you can catch me first." },
		"Why, you insolent, little-- Ahem, ahem, ahem. Your words don't matter. Time for me to pull out the big guns. I do hope you're ready. If not, you will suffer.",
		{ me = "#b(Oh no! Schiller's attack HALVED your HP! He's tougher than you anticipated.)#k" },
		"I say, got any more big words, kiddo? I'll make sure Gelimer performs some especially atrocious experiments on you. But I'll be nice if you come with me quiet-like.",
		{ npc = resistance.npc.j, text = "Hold it right there!" },
	})
	direction.finish(user)
	user:gainHp(-(user.hp // 2))
	user:warp(resistance.field.jToTheRescue, "st00")
end

return resistance
