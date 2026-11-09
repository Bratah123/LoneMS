--!strict
-- The Cygnus Knights tutorial (Quest.wz 20820-20839, Map.wz 130030000-130030106), creation to Ereve
local direction = require("lib/direction")

local tutorial = {}

tutorial.kNotStarted = 0
tutorial.kStarted = 1
tutorial.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
tutorial.kSharedInstance = 0
-- Quest.wz 20860 lvmin: the tutorial acts and mobs give no EXP, so its exit portal raises the rest
tutorial.kClassPickLevel = 10
-- Quest.wz job demand of the tutorial quests
tutorial.kNoblesseJob = 1000

tutorial.quest = {
	cityOfEreve = 20820,
	knightsOrientation = 20821,
	pathOfBravery = 20822,
	questionAndAnswer = 20823,
	knightsCavalier = 20824,
	wellBehavedStudent = 20825,
	ereveHistory = 20826,
	whatsNext = 20827,
	physicalTraining = 20828,
	battleBasics1 = 20829,
	muchNeededBreak = 20830,
	battleBasics2 = 20831,
	lessonInterrupted = 20832,
	tinyBird = 20833,
	tranquilGarden = 20834,
	chiefKnights = 20835,
	lessonResumed = 20836,
	skills = 20837,
	certifiedKnight = 20838,
	meetingWithEmpress = 20839,
}

-- Quest.wz 20833 complete demand: infoNumber 20833, infoex value
tutorial.gardenRecord = "gardenIn"
-- The record of Lesson 2 (20828) once the player touched the flag, which its end script reads
tutorial.flagRecord = "flag"

tutorial.field = {
	forestOfBeginning = 130030000,
	knightOrientation = 130030100,
	forestOfBeginnings = 130030101,
	physicalTrainingYard = 130030102,
	drillHall = 130030103,
	tranquilGarden = 130030104,
	drillHall2 = 130030105,
	testSite = 130030106,
	ereve = 130000000,
}

-- Map.wz 130000000 portal east00, the arrival from the Empress Road
tutorial.ereveArrivalPortal = "east00"

tutorial.npc = {
	kiku = 1102100,
	kimu = 1102101,
	kizan = 1102102,
	kinu = 1102103,
	kia = 1102104,
	cygnus = 1102106,
	neinheart = 1102107,
	mihile = 1102108,
	oz = 1102109,
	irena = 1102110,
	eckhart = 1102111,
	hawkeye = 1102112,
	tinyBird = 1102113,
	kimuTrainingYard = 1102114,
}

tutorial.item = {
	featheredNoblesseHat = 1003769,
	electrolyteDrink = 2001555,
	proofOfExam = 4033670,
	-- Kia's chair "of my own design" (20838 Say), the one Noblesse Chair in String.wz
	noblesseChair = 3010060,
}

tutorial.mob = {
	trainingTimu = 9300732,
}

-- The solo events of the Drill Halls and the Test Site
tutorial.event = {
	drillHall = "cygnus_drill_hall",
	drillHall2 = "cygnus_drill_hall2",
	testSite = "cygnus_exam",
}

export type Lesson = { mob: number, x: number, y: number, count: number }

-- Kizan's lesson mobs: on the left platform of each Drill Hall, kept at their count
tutorial.lesson = {
	tino = { mob = 9300730, x = -364, y = -7, count = 3 } :: Lesson,
	elementalSlashTino = { mob = 9300731, x = -364, y = -6, count = 5 } :: Lesson,
}

-- Skill.wz 1000.img, the Noblesse skills a new Cygnus Knight is created with
local creationSkills = { 10001244, 10000252, 10001253, 10001254, 10001245 }
-- Skill.wz 1000.img common/maxLevel of every creation skill
local creationSkillLevel = 1

local guidePath = "Effect/OnUserEff.img/guideEffect/cygnusTutorial/"
local lessonPath = "UI/tutorial.img/"
local lessonSound = "Aran/balloon"

-- Effect.wz OnUserEff guideEffect/cygnusTutorial hints over the avatar
tutorial.guide = {
	arrival = 0,
	talkToKimu = 1,
	equipHat = 5,
	sitDown = 10,
}
-- The second arrival hint follows the first (3900 ms of frames) after this wait
tutorial.kArrivalHintMs = 5000

-- UI.wz tutorial.img lesson pictures
tutorial.lessonHint = {
	drink = 3,
	attack = 4,
	skillWindow = 7,
	skillAttack = 8,
	boxes = 9,
}

function tutorial.showGuide(user: User, index: number)
	user:showAvatarOriented(`{guidePath}{index}`)
end

function tutorial.showLesson(user: User, index: number)
	user:fieldSound(lessonSound)
	user:showAvatarOriented(`{lessonPath}{index}`)
end

-- True while the quest is started or done
function tutorial.reached(user: User, questId: number): boolean
	return user:questState(questId) ~= tutorial.kNotStarted
end

function tutorial.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == tutorial.kStarted
end

-- Starts then completes a quest with no end NPC. True once it is complete
function tutorial.pass(quest: Quest): boolean
	if quest.state == tutorial.kNotStarted and not quest:start() then
		return false
	end
	if quest.state == tutorial.kStarted and not quest:complete() then
		return false
	end
	return quest.state == tutorial.kCompleted
end

-- Teaches a Noblesse any creation skill it lacks (made before creation granted them)
function tutorial.teachCreationSkills(user: User)
	if user.job ~= tutorial.kNoblesseJob then
		return
	end
	for _, skill in creationSkills do
		if user:skillLevel(skill) == 0 then
			user:teachSkill(skill, creationSkillLevel)
		end
	end
end

-- A copy of the field for this user alone; the enter script runs again inside it
function tutorial.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == tutorial.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

-- Spawns a lesson's mobs up to its count in the user's field
function tutorial.fillLesson(field: Field, lesson: Lesson)
	local missing = lesson.count - field:mobCount(lesson.mob)
	if missing > 0 then
		field:spawnMobs(lesson.mob, lesson.x, lesson.y, missing)
	end
end

-- The same from an event hook, for the instance's copy of the field
function tutorial.refillLesson(instance: Instance, fieldId: number, lesson: Lesson)
	local missing = lesson.count - instance:mobCount(fieldId, lesson.mob)
	if missing > 0 then
		instance:spawnMobs(fieldId, lesson.mob, lesson.x, lesson.y, missing)
	end
end

-- The arrival hints in 130030000; the wait between them needs the direction mode
function tutorial.arrivalHints(user: User)
	tutorial.showGuide(user, tutorial.guide.arrival)
	direction.begin(user, { lock = false })
	user:delay(tutorial.kArrivalHintMs)
	tutorial.showGuide(user, tutorial.guide.talkToKimu)
	direction.finish(user)
end

-- The tutorial's EXP: up to the class pick level, never past it
function tutorial.raiseToClassPickLevel(user: User)
	if user.level < tutorial.kClassPickLevel then
		user:gainExp(user:expToLevel(tutorial.kClassPickLevel))
	end
end

export type Line = direction.Line

function tutorial.me(text: string): Line
	return { text = text, player = true }
end

function tutorial.by(speaker: number, text: string): Line
	return { text = text, speaker = speaker }
end

local function speakerOf(npc: Npc, line: Line): Npc
	local speaker = line.speaker
	if speaker ~= nil and speaker ~= npc.id then
		return npc:speaker(speaker)
	end
	return npc
end

-- Every line as Next. An ask or a closing line follows
function tutorial.talk(npc: Npc, lines: { Line })
	for _, line in lines do
		speakerOf(npc, line):sayNext(line.text, { playerSpeaks = line.player })
	end
end

function tutorial.close(npc: Npc, line: Line)
	speakerOf(npc, line):sayOk(line.text, { playerSpeaks = line.player })
end

return tutorial
