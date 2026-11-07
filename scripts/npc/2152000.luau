--!strict
-- Ferdi (2152000), Edelstein's Headmaster: 23000, the invitation 23010, the Special Training calls and 23060
local resistance = require("lib/resistance")

local kNotStarted = resistance.kNotStarted
local kStarted = resistance.kStarted

-- Quest.wz Say 23000: the Headmaster's advice, the townspeople, the closing question
local function spillIt(quest: Quest): boolean
	if quest.state == kNotStarted then
		if not quest:canStart() then
			return false
		end
		npc:askMenu("Why, hello there, young #h #. There's no school today, so what brings you here? Are you having trouble with your homework? Perhaps I can help.", {
			"I need to get to Level 10, and quick! I figured you'd know how, Headmaster.",
		})
		npc:askMenu("(Headmaster Ferdi runs a hand along his bushy beard.)\r\nLevel 10, eh? You must be the one that-- Ah, nevermind. Sure, I can help. Leveling up is easy. All you have to do is gain some life and combat experience.", {
			"Life and combat experience? You mean EXP? Well, how am I supposed to do that?",
		})
		if not npc:askAccept("There are many ways, but I suggest you start by helping the citizens of Edelstein, #h #. Talk to people who need help and offer them a hand. You'll level up to 10 in no time. How's that sound?") then
			npc:sayOk("Well, if you don't like the idea of helping others, you can head left and find some monsters around your level. Eliminating them will reward you some EXP, but I heartily recommended helping the townspeople first. That will reward you far more experience.")
			return true
		end
		if quest:start() then
			npc:sayOk(`Very good, very good. Go talk to #bthe residents of Edelstein and see how you can help them#k. I think just about everyone in town could use a helping hand, but I recommend you start with #b#p{resistance.npc.elex}#, the Kindergarten Teacher#k, since he's nearby.`)
		end
		return true
	end
	if quest.state ~= kStarted then
		return false
	end
	if not quest:canComplete() then
		npc:sayOk("There are still folks who could use your help. Check your #bQuest Window#k to make sure you haven't forgotten anyone.")
		return true
	end
	local answer = npc:askMenu("Ah, you're back, young #h #! And how do you feel? Did you enjoy helping others?", {
		"It's such a rush to help people! Already, Edelstein seems like a brighter place to live.",
		"Ugh, I don't know why people keep asking me for help. Read my lips: SO not interested.",
		"Meh, whatever. I want to take a nap now.",
	})
	if answer == 1 then
		npc:sayOk("Did you not find it rewarding, #h #? Bringing other people joy is a reward in and of itself.")
		return true
	elseif answer == 2 then
		npc:sayOk("Yes, you must be exhausted. Why don't you get some rest and return when you've recharged your energy?")
		return true
	end
	if quest:complete() then
		npc:sayOk("(The Headmaster smiles at you, a twinkle in his eye.)\r\nI suspected you might feel that way, #h #.")
	end
	return true
end

-- Quest.wz Say 23010: the reward at level 10 is the invitation
local function invite(quest: Quest): boolean
	if quest.state == kNotStarted then
		if not quest:canStart() then
			return false
		end
		if not user:canExchange({ [resistance.item.invitation] = 1 }) then
			npc:sayOk("#h #! You've reached Lv. 10! Marvelous. I have a reward for you, but make some room in your Use inventory first.")
			return true
		end
		if not npc:askAccept("#h #! You've reached Lv. 10! Marvelous. Allow me to reward you for doing such a great job.\r\n(There is a twinkle in the Headmaster's eye.)\r\nIt's something I know you've wanted for a while...") then
			npc:sayOk("You don't even want to know what the reward is? Are you sure? It's something I know you've been wanting...")
			return true
		end
		if quest:start() then
			npc:sayOk("#bOpen the Use tab of your inventory and use the invitation I just gave you#k. Do so right away. You won't regret it.")
		end
		return true
	end
	if quest.state ~= kStarted then
		return false
	end
	if user:hasItem(resistance.item.invitation) then
		npc:sayOk("#bOpen the Use tab of your inventory and use the invitation I just gave you#k. Do so right away. You won't regret it.")
		return true
	end
	npc:sayOk(`You haven't used your #t{resistance.item.invitation}# yet? Many people are waiting on you... If you lost the invitation or if it didn't do what you wanted, talk to me again after #bforfeiting the quest#k.`)
	return true
end

type Call = { lines: { resistance.Line }, question: string, yes: string, no: string }

-- Quest.wz Say 23021, 23031 and 23041: the Headmaster's Special Training passwords
local calls: { Call } = {
	{
		lines = { "Hello, #h #. You've already reached Level 30, I see. You must be diligently studying and working hard to gain experience. I'm proud of you." },
		question = "We are planning to hold an #bafter school Special Training session#k for those who have reached Lv. 30. If you're not too busy, I'd like to invite you...",
		yes = "The after-school special training will be run by your homeroom teacher. Please #bhead into the school#k. I have reason to believe your class will be both enjoyable and productive.",
		no = "Ah, tired of studying already? But there's still so much for you to learn. Please, think it over. This training can really help you.",
	},
	{
		lines = { "Hello, #h #. You've grown quite a bit since we last met. Level 60 already... Wonderful. It is such a delight to have a student like you." },
		question = "Now, we have a #bSpecial Training Field Trip#k planned for students who have shown outstanding achievements. I'd like to encourage you to participate.",
		yes = "Your #bhomeroom teacher#k will hold the Special Training Field Trip in the classroom, #h #. Head to the #bschool#k and find out what the field trip entails. I look forward to seeing your progress.",
		no = "Give the Field Trip a chance. It'll be quite enlightening, I promise.",
	},
	{
		lines = {
			"#h #! Are you busy? We're doing an emergency drill to round up all students participating in the Special Training program.",
			{ me = "An emergency call? For what? Did something happen?" },
			"Oh, no, it's just a drill. Don't worry. But do head over to your classroom as soon as humanly possible. Go right NOW, if you can. Now, #h #.",
		},
		question = "Yes, head over to the classroom. The sooner the better. Snip snap, get a move on, GO.",
		yes = "Your homeroom teacher won't be there. Instead, meet a, uh, substitute teacher in charge of emergency drills. Now head to the #bSchool#k and talk to the teacher. Hurry!",
		no = "I know students occasionally lack motivation, but sometimes some things are simply TOO important. Now, talk to me again.",
	},
}

local function offerCall(quest: Quest, call: Call): boolean
	if quest.state ~= kNotStarted or not quest:canStart() then
		return false
	end
	if resistance.offer(npc, quest, call.lines, call.question, call.no) then
		npc:sayOk(call.yes)
	end
	return true
end

local function specialTraining(): boolean
	local row = resistance.classOf(user.job)
	if row == nil then
		return false
	end
	local quests = { row.secondJobCall, row.thirdJobCall, row.fourthJobCall }
	for index, questId in quests do
		if offerCall(user:quest(questId), calls[index]) then
			return true
		end
	end
	return false
end

-- Quest.wz Say 23060 and its plain act: the Special Training Master medal and Hero's Echo
local masterMedal = 1142246

local function endOfTraining(quest: Quest): boolean
	if quest.state == kNotStarted then
		if not quest:canStart() then
			return false
		end
		resistance.talk(npc, {
			"Hello, #h #.",
			"A long time has passed since we first began our Special Training together. Thank you for your dedication and hard work.",
		})
		npc:sayNextPrev("We have one last session remaining. Do you remember how it was when you first started out?")
		if not quest:start() then
			return true
		end
	end
	if quest.state ~= kStarted then
		return false
	end
	if not user:canExchange({ [masterMedal] = 1 }) then
		npc:sayOk("I'd like to give you a little present, but make some room in your Equip inventory first.")
		return true
	end
	resistance.talk(npc, {
		"You were a clueless rookie. Then, you became a student who participated in Special Training. Since then, you've proved yourself time and time again. I am proud of what you've achieved.",
		"You no longer have anything to learn through Special Training. You've surpassed your teacher and achieved the impossible. But this isn't the end of your growth. You still have lots to learn, not from a teacher, but from the world.",
		"Let this be a new beginning, a new chapter in your life. You can further improve yourself and become stronger until the day our town is freed. I'd like to give you a little present in wishing you good luck on your future endeavors.",
	})
	if quest:complete() then
		npc:sayOk("Hero's Echo... An appropriate skill for the hero who will one day free Edelstein. This ends your Special Training.")
	end
	return true
end

if invite(user:quest(resistance.quest.invitation)) then
	return
end
if spillIt(user:quest(resistance.quest.spillIt)) then
	return
end
if specialTraining() then
	return
end
if endOfTraining(user:quest(resistance.quest.endOfTraining)) then
	return
end
npc:sayOk("Why, hello there, young #h #. There's no school today, so what brings you here? Study hard and play hard, and remember: Edelstein is your home.")
