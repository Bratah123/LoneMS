--!strict
-- The Mihile job advancements 20806-20810, 20320 / 20321, 20410-20412 and the steps after the 4th job
local cygnus = require("lib/cygnus_advancement")
local mihile = require("lib/mihile")

local advancement = {}

advancement.quest = {
	proposal = 20806,
	firstExam = 20807,
	secondExam = 20808,
	thirdExam = 20809,
	apprenticeKnight = 20810,
	qualification = 20320,
	qualificationStart = 20321,
	chiefKnight = 20410,
	ensorcelledKnights = 20411,
	approach = 20412,
	greatHonor = 20420,
	empressGrace = 20617,
}

advancement.field = {
	entryTestingGrounds = 913070800,
	testingGrounds = 913070200,
	ereveGarden = 913070100,
}

advancement.event = {
	firstExam = "mihile_exam1",
	thirdJob = "mihile_exam3",
	fourthJob = "mihile_exam4",
}

advancement.mob = {
	deceptiveCygnus = 9001053,
}

advancement.npc = {
	matthias = 1103002,
	mapleAdministrator = 9010000,
}

advancement.skill = {
	heroesEcho = 50001005,
	knightsWatch = 50001214,
}

-- The titles 29976-29980 and the medal each one needs held
advancement.titles = {
	{ quest = 29976, medal = mihile.medal.first },
	{ quest = 29977, medal = mihile.medal.second },
	{ quest = 29978, medal = mihile.medal.third },
	{ quest = 29979, medal = mihile.medal.fourth },
	{ quest = 29980, medal = mihile.medal.fifth },
}

-- InventoryType::kEquip, the tab freeSlots counts
local equipTab = 1
-- 20810 gives the Gladius and the medal, plus a spare slot for the Soul Shield
local apprenticeRoom = 3
-- 20320 and 20411 give the medal, plus a spare slot for the Soul Shield
local knightRoom = 2

local refusal = "You cannot advance right now. Come back to me later."
local roomRefusal = "Please make room in your Equip inventory."

export type Exam = {
	quest: number,
	offer: string,
	accepted: string,
	declined: string,
	passed: string,
}

-- Kiku's Knighthood Examinations, from Quest.wz Say.img
local exams: { Exam } = {
	{
		quest = advancement.quest.firstExam,
		offer = "The first exam will test your strength. Matthias, one of my scouts at Kerning City, will assist. Talk to him, go to the Entry Testing Grounds, and eliminate Exam Instructor Tae Roon. He won't fight back, but beating him in the time limit will require you to actually put some effort into it. Do not disappoint me.",
		accepted = "Go to Kerning City and meet with Matthias.",
		declined = "I didn't think you were ready anyway.",
		passed = "You passed the first exam. I will give you the next one soon. It's only the start, so good luck!",
	},
	{
		quest = advancement.quest.secondExam,
		offer = "The second exam is about your ability to carry out missions. Go to the Young Forest and hunt #bSurgeon Eyes#k to collect #b#e50 #t4000621#s#k#n.",
		accepted = "The Young Forest is in the deepest part of the North Forest in Ellinia.",
		declined = "Quitting already, are we?",
		passed = "You've made it past another test. The third will begin soon. Prepare yourself.",
	},
	{
		quest = advancement.quest.thirdExam,
		offer = "The third exam will test your courage. Face #b#eStumpy#k#n, the king of Gusty Peak, and show me the extent of your bravery.",
		accepted = "Stumpy can be found in Gusty Peak of Perion.",
		declined = "Quitting already, are we?",
		passed = "Brave enough, I suppose. I will bestow the title of apprentice knight upon you when you reach level 30. Return to me at that time.",
	},
}

local function isAdvancementShield(itemId: number): boolean
	for _, shield in mihile.shield do
		if shield == itemId then
			return true
		end
	end
	return false
end

-- Replaces only an empty slot or an earlier advancement shield, else the new one goes to the Equip tab
local function wearShield(user: User, shield: number)
	local worn = user:wornItemFor(shield)
	if (worn == 0 or isAdvancementShield(worn)) and user:wearNewEquip(shield) then
		return
	end
	user:gainItem(shield)
end

local function isOpen(quest: Quest, npcId: number): boolean
	return quest.state == mihile.kStarted or (quest.state == mihile.kNotStarted and quest:canStart(npcId))
end

-- Starts a quest the client may have auto started already
local function ensureStarted(quest: Quest, npcId: number): boolean
	return quest.state == mihile.kStarted or quest:start(npcId)
end

-- Apprentice Knight (20810), start script at Cygnus: the 2nd job
function advancement.apprenticeKnight(npc: Npc, user: User, quest: Quest)
	if user.job ~= mihile.job.first or quest.state == mihile.kCompleted then
		npc:sayOk("You have already been named an apprentice knight.")
		return
	end
	if not isOpen(quest, npc.id) then
		npc:sayOk("Pass Kiku's three Knighthood Examinations and reach level #b30#k, then come back to me.")
		return
	end
	if not npc:askYesNo("Congratulations on passing your trials, Mihile. Are you prepared to be declared an official apprentice knight?") then
		npc:sayOk("Come back to me when you are prepared.")
		return
	end
	if user.job ~= mihile.job.first or quest.state == mihile.kCompleted then
		return
	end
	if user:freeSlots(equipTab) < apprenticeRoom then
		npc:sayOk(roomRefusal)
		return
	end
	if not ensureStarted(quest, npc.id) or not quest:complete(npc.id) then
		npc:sayOk(refusal)
		return
	end
	user:setJob(mihile.job.second)
	wearShield(user, mihile.shield.second)
	npc:sayOk("I now pronounce you an Apprentice Knight! I've given you some SP to use. Make us proud.")
end

-- The 20807 test: Matthias sends the user into a private Entry Testing Grounds
function advancement.matthias(npc: Npc, user: User)
	local exam = user:quest(advancement.quest.firstExam)
	if not mihile.isMihile(user) or exam.state ~= mihile.kStarted then
		npc:sayOk("I am #p1103002#, a scout of the Cygnus Knights. Kerning City is full of shady types, so I keep my eyes open.")
		return
	end
	if exam:canComplete(mihile.npc.kiku) then
		npc:sayOk(`You've already defeated #b#o9001057##k. Report back to #b#p{mihile.npc.kiku}##k in Ereve.`)
		return
	end
	if not npc:askYesNo(`Would you like to try the first test? You will have {mihile.examSeconds // 60} minutes to defeat #b#o9001057##k at the Entry Testing Grounds.`) then
		npc:sayOk("Come back when you are ready for the test.")
		return
	end
	if exam.state ~= mihile.kStarted then
		return
	end
	user:createInstance(advancement.event.firstExam, advancement.field.entryTestingGrounds)
end

-- Knight's Qualification Exam (20320), end script at Neinheart: the 3rd job
function advancement.officialKnight(npc: Npc, user: User, quest: Quest)
	if user.job ~= mihile.job.second or quest.state ~= mihile.kStarted or not quest:canComplete(npc.id) then
		npc:sayOk("Defeat #b100 exam monsters#k in the Advancement Testing Grounds within the time limit.")
		return
	end
	if not npc:askYesNo("Now you're a REAL knight. Would you like to take your Job Advancement?") then
		npc:sayOk("Talk to me again when you are prepared.")
		return
	end
	if user.job ~= mihile.job.second or quest.state ~= mihile.kStarted then
		return
	end
	if user:freeSlots(equipTab) < knightRoom then
		npc:sayOk(roomRefusal)
		return
	end
	if not quest:complete(npc.id) then
		npc:sayOk(refusal)
		return
	end
	user:setJob(mihile.job.third)
	user:gainItem(mihile.medal.third)
	wearShield(user, mihile.shield.third)
	npc:sayOk(`From now on, you are an Official Knight of Light. Wear the #b#t{mihile.shield.third}##k with pride.`)
end

-- Ensorcelled Knights (20411), end script at Neinheart: the 4th job
function advancement.chiefKnight(npc: Npc, user: User, quest: Quest)
	if user.job ~= mihile.job.third or quest.state ~= mihile.kStarted or not quest:canComplete(npc.id) then
		npc:sayOk("Put a stop to 100 of the Ensorcelled Knights before it is too late. Tell me when you're prepared for battle.")
		return
	end
	npc:sayNext("Cygnus is safe and the knights will be back to normal soon. I've even heard some of them referring to you as the new Chief Knight. It looks like you have no choice but to take up my proposal.")
	if user.job ~= mihile.job.third or quest.state ~= mihile.kStarted then
		return
	end
	if user:freeSlots(equipTab) < knightRoom then
		npc:sayOk(roomRefusal)
		return
	end
	if not quest:complete(npc.id) then
		npc:sayOk(refusal)
		return
	end
	user:setJob(mihile.job.fourth)
	user:gainItem(mihile.medal.fourth)
	wearShield(user, mihile.shield.fourth)
	npc:sayOk(`You are now the Chief Knight of the Dawn Warriors. Wear the #b#t{mihile.shield.fourth}##k with pride.`)
end

-- 20321 start script and Neinheart: the 20320 test copy, 20321 itself never starts
function advancement.qualificationTest(npc: Npc, user: User)
	local exam = user:quest(advancement.quest.qualification)
	if exam.state ~= mihile.kStarted then
		npc:sayOk("You are not taking the Knight's Qualification Exam.")
		return
	end
	if exam:canComplete(npc.id) then
		advancement.officialKnight(npc, user, exam)
		return
	end
	if not npc:askYesNo("You will have a short amount of time to dispatch 100 monsters. The test must be seen through to its end or abandoned for later. There is no middle ground. Are you ready?") then
		npc:sayOk("I will never understand this lack of confidence you seem to have.")
		return
	end
	if exam.state ~= mihile.kStarted then
		return
	end
	user:createInstance(advancement.event.thirdJob, advancement.field.testingGrounds)
end

-- 20412 start script and Neinheart: the 20411 test copy, 20412 itself never starts
function advancement.ensorcelledTest(npc: Npc, user: User)
	local exam = user:quest(advancement.quest.ensorcelledKnights)
	if exam.state ~= mihile.kStarted then
		npc:sayOk("Ereve is safe for now.")
		return
	end
	if exam:canComplete(npc.id) then
		advancement.chiefKnight(npc, user, exam)
		return
	end
	if not npc:askYesNo("The Empress is in danger! Mihile, you must save her!") then
		npc:sayOk("Time is of the essence. Do you still not understand the seriousness of the situation?")
		return
	end
	if exam.state ~= mihile.kStarted then
		return
	end
	user:createInstance(advancement.event.fourthJob, advancement.field.ereveGarden)
end

-- A Great Honor (20420), start script at Cygnus: the start act gives the medal, then Hero's Echo
function advancement.greatHonor(npc: Npc, user: User, quest: Quest)
	local echo = advancement.skill.heroesEcho
	if quest.state == mihile.kCompleted then
		if user:skillLevel(echo) == 0 then
			user:teachSkill(echo, 1, 1)
		end
		npc:sayOk("Your courage is a constant source of comfort for me. I know it's a difficult request, but I expect nothing but the best for the Dawn Warriors.")
		return
	end
	if not isOpen(quest, npc.id) then
		npc:sayOk("Knight of light, your presence has been an inspiration for our people.")
		return
	end
	if not npc:askYesNo("Knight of light, protector of virtue, your presence has been an inspiration for our people. I only hope I do not place too much weight on your shoulders, for I have another favor I must ask. \r\nP-please. Take on the training of the Noblesse who wish to follow you as Dawn Warriors. You're the only one who can!") then
		npc:sayOk("I knew you would accept. But you seem troubled... is there something I can help with?")
		return
	end
	if quest.state == mihile.kNotStarted and not user:canHold(mihile.medal.fifth) then
		npc:sayOk(roomRefusal)
		return
	end
	if quest.state == mihile.kCompleted or not ensureStarted(quest, npc.id) or not quest:complete(npc.id) then
		npc:sayOk(refusal)
		return
	end
	user:teachSkill(echo, 1, 1)
	npc:sayOk("I have given you a medal befitting a teacher and the skill necessary to become a member of the Maple Alliance. Your courage is a constant source of comfort for me. I expect nothing but the best for the Dawn Warriors.")
end

-- Empress's Grace (20617) at Cygnus, by its act: offered without the bulb, ended with 5 Peridots
local function empressGrace(npc: Npc, user: User): boolean
	local quest = user:quest(advancement.quest.empressGrace)
	if quest.state == mihile.kNotStarted and quest:canStart(npc.id) then
		npc:askMenuText("#b#h0##k, have you been looking for me?\r\n#L0##bYes. I need your grace... your blessing.#l")
		if not npc:askAccept("You want to be more powerful. But, I am afraid that I'm too... weak right now. Do you think... could you help me, #b#h0##k?") then
			npc:sayOk("Do you need more time?\r\n I am still too weak to offer you anything...")
			return true
		end
		if not quest:start(npc.id) then
			npc:sayOk(refusal)
			return true
		end
		npc:sayNext("Much of my strength can be restored with a Peridot gem. It can harness the power of the sun.")
		npc:sayOk("Sometimes, but not often, #rRashes#k and #rDark Rashes#k of Leafre carry Peridots. If you could bring me #b5 Peridots#k, I might have the strength to bless you.")
		return true
	end
	if quest.state ~= mihile.kStarted or not quest:canComplete(npc.id) then
		return false
	end
	npc:sayNext("I can feel the power of the sun radiating from those gems! You've done so well!")
	if not quest:complete(npc.id) then
		npc:sayOk(refusal)
		return true
	end
	npc:sayOk("I have blessed you with strength.\r\nThough my magic is still weak, you will have greater reserves of health and magic. Take a look at your Skills and see for yourself.")
	return true
end

-- The title quests 29976-29980 without the bulb, once their medal is held
local function awardTitles(npc: Npc, user: User): boolean
	for _, title in advancement.titles do
		local quest = user:quest(title.quest)
		if isOpen(quest, advancement.npc.mapleAdministrator) then
			local result = cygnus.recordTitle(user, quest, title.medal)
			if result == "full" then
				npc:sayOk(`You have earned the title of #b<{quest.name}>#k. Make room in your Equip inventory for its medal.`)
				return true
			end
			if result == "given" then
				npc:sayOk(`You have earned the title of #b<{quest.name}>#k. Wear its medal with pride.`)
				return true
			end
		end
	end
	return false
end

local function empress(npc: Npc, user: User): boolean
	local apprentice = user:quest(advancement.quest.apprenticeKnight)
	if user.job == mihile.job.first and isOpen(apprentice, npc.id) then
		advancement.apprenticeKnight(npc, user, apprentice)
		return true
	end
	local honor = user:quest(advancement.quest.greatHonor)
	local echoMissing = honor.state == mihile.kCompleted and user:skillLevel(advancement.skill.heroesEcho) == 0
	if isOpen(honor, npc.id) or echoMissing then
		advancement.greatHonor(npc, user, honor)
		return true
	end
	if empressGrace(npc, user) then
		return true
	end
	return awardTitles(npc, user)
end

-- Neinheart's Proposal (20806): the act gives the EXP
local function proposal(npc: Npc, user: User): boolean
	local quest = user:quest(advancement.quest.proposal)
	if not isOpen(quest, npc.id) then
		return false
	end
	if not npc:askAccept("Mihile, I have a proposal for you. Take up your father's mantle? Become the new Knight of Light.") then
		npc:sayOk("Pity, I thought you would have a little bit of courage in that thick skull.")
		return true
	end
	if quest.state == mihile.kCompleted or not ensureStarted(quest, npc.id) or not quest:complete(npc.id) then
		npc:sayOk(refusal)
		return true
	end
	npc:sayOk("Good. It will be a tough path, but you will survive. You'll start as an apprentice knight and work your way up. There will be a Knighthood Examination to set you on your path. If you think you're ready, you can begin.")
	return true
end

-- Knight's Qualification Exam (20320): the offer, the test copy and the 3rd job
local function qualification(npc: Npc, user: User): boolean
	local quest = user:quest(advancement.quest.qualification)
	if quest.state == mihile.kStarted then
		if not quest:canComplete(npc.id) then
			return false
		end
		advancement.qualificationTest(npc, user)
		return true
	end
	if not isOpen(quest, npc.id) then
		return false
	end
	if not npc:askAccept("You reached Level 60, Mihile. It is time for you to take on the mantle of a true knight. Do not think it will be easy. The exam can be quite rigorous.") then
		npc:sayOk("I will never understand this lack of confidence you seem to have.")
		return true
	end
	if not ensureStarted(quest, npc.id) then
		npc:sayOk(refusal)
		return true
	end
	npc:sayOk("Talk to me again when you are prepared to enter the Advancement Testing Grounds.")
	return true
end

-- Chief Knight of Light (20410): Neinheart's talk ends it at once
local function chiefKnightOffer(npc: Npc, user: User): boolean
	local quest = user:quest(advancement.quest.chiefKnight)
	if not isOpen(quest, npc.id) then
		return false
	end
	npc:askMenuText("Mihile, the others seem to trust you. There is even among the younger knights about who can be as good as you have supposedly become. As you know, I am not one to waste a resource... \r\n#L0##bWhat do you want me to do now, Neinheart?#l")
	npc:askMenuText("The knights' numbers have grown too swiftly. Managing them into meaningful action has become nigh impossible. I plan on dividing them into five distinct groups based on their specialties, and I want you to lead one. Will you take on the responsibility of heading the Dawn Warriors? \r\n#L0##bCan't you get somebody else to do it?#l")
	npc:askMenuText("I'm not the sort of man to accept substitutes. Cygnus needs you to take on this position.\r\n#L0##bI don't know, this is pretty sudden. Can you at least give me a little time to think about it?#l")
	if quest.state == mihile.kCompleted or not ensureStarted(quest, npc.id) or not quest:complete(npc.id) then
		npc:sayOk(refusal)
		return true
	end
	npc:sayOk("Fine. Take your time to bat the decision about in that dense skull of yours and then come back to me when you're ready to accept.")
	return true
end

-- Ensorcelled Knights (20411): the offer, the test copy and the 4th job
local function ensorcelledKnights(npc: Npc, user: User): boolean
	local quest = user:quest(advancement.quest.ensorcelledKnights)
	if quest.state == mihile.kStarted then
		if not quest:canComplete(npc.id) then
			return false
		end
		advancement.ensorcelledTest(npc, user)
		return true
	end
	if not isOpen(quest, npc.id) then
		return false
	end
	if not npc:askAccept("I hope you're happy, Mihile! While you were off pondering your little problems, Ereve was invaded. Now there is a mob of knights ensnared by evil magic attempting to harm Cygnus! Take care of it!") then
		npc:sayOk("Time is of the essence. Do you still not understand the seriousness of the situation?")
		return true
	end
	if not ensureStarted(quest, npc.id) then
		npc:sayOk(refusal)
		return true
	end
	npc:sayOk("I will see that you find the troublemakers. Talk to me when you're ready for battle.")
	return true
end

local function neinheart(npc: Npc, user: User): boolean
	if user.job == mihile.job.first then
		return proposal(npc, user)
	end
	if user.job == mihile.job.second then
		return qualification(npc, user)
	end
	if user.job == mihile.job.third then
		return chiefKnightOffer(npc, user) or ensorcelledKnights(npc, user)
	end
	return false
end

-- Kiku offers and ends 20807-20809 by their acts; an exam still running is left to the quest window
local function kiku(npc: Npc, user: User): boolean
	if user.job ~= mihile.job.first then
		return false
	end
	for _, exam in exams do
		local quest = user:quest(exam.quest)
		if quest.state == mihile.kNotStarted then
			if not quest:canStart(npc.id) then
				return false
			end
			if not npc:askAccept(exam.offer) then
				npc:sayOk(exam.declined)
				return true
			end
			if not ensureStarted(quest, npc.id) then
				npc:sayOk(refusal)
				return true
			end
			npc:sayOk(exam.accepted)
			return true
		end
		if quest.state == mihile.kStarted then
			if not quest:canComplete(npc.id) then
				return false
			end
			if not quest:complete(npc.id) then
				npc:sayOk(refusal)
				return true
			end
			npc:sayOk(exam.passed)
			return true
		end
	end
	return false
end

-- Ereve Garden (913070100) on every entry: a copy while 20411 is open, else back to Ereve
function advancement.enterGarden(user: User)
	local open = user:questState(advancement.quest.ensorcelledKnights) == mihile.kStarted
	if user.instanceId == cygnus.kSharedInstance then
		if open then
			user:createInstance(advancement.event.fourthJob, advancement.field.ereveGarden)
		end
		user:warp(mihile.field.ereve)
	end
	if open then
		user:message("Defeat the Ensorcelled Knights and protect the Empress!")
	end
end

-- Neinheart, Cygnus and Kiku: false when the user is no Mihile or no step of the advancements applies
function advancement.npcTalk(npc: Npc, user: User): boolean
	if not mihile.isMihile(user) then
		return false
	end
	if npc.id == mihile.npc.neinheart then
		return neinheart(npc, user)
	end
	if npc.id == mihile.npc.empress then
		return empress(npc, user)
	end
	if npc.id == mihile.npc.kiku then
		return kiku(npc, user)
	end
	return false
end

-- Neinheart's exam entry, after the story and temple steps so it hides none
function advancement.npcRemind(npc: Npc, user: User): boolean
	if not mihile.isMihile(user) or npc.id ~= mihile.npc.neinheart then
		return false
	end
	if user.job == mihile.job.second and user:questState(advancement.quest.qualification) == mihile.kStarted then
		advancement.qualificationTest(npc, user)
		return true
	end
	if user.job == mihile.job.third and user:questState(advancement.quest.ensorcelledKnights) == mihile.kStarted then
		advancement.ensorcelledTest(npc, user)
		return true
	end
	return false
end

return advancement
