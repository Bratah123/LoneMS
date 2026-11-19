--!strict
if user.fieldId == 957020001 then
	npc:sayOk("The Evolution System is my creation. Stand away from the terminal.")
	return
end

-- Gelimer (2154009 in the Second Square, 2159349): his loyalty quiz (Quest.wz Say 23047) gives the Key Card
local resistance = require("lib/resistance")

type Question = { text: string, choices: { string }, answer: number, wrong: { [number]: string } }

-- Quest.wz Say 23047 pages 0-4 with their stop answers, 0-based here
local questions: { Question } = {
	{
		text = "Muahahaha! The experiment is progressing flawlessly! I'll have this weapon ready for the big boss upstairs in no time. No time at all! Hey, who're you? I've never seen you before! What're you doing here?!",
		choices = {
			"Eh, not like I've seen you before either...",
			"I'm a new member of the Black Wings. I joined just a little while ago.",
			"Did you lose your memory or something? We met yesterday!",
		},
		answer = 1,
		wrong = {
			[0] = "I can tell when you're being condescending and I do NOT care for it. Do not care for it at all.",
			[2] = "Strange, strange. I don't remember you at all... Very strange, indeed.",
		},
	},
	{
		text = "Is that so? No wonder I didn't recognize you. What are you doing here? Most members don't come to the Second Square...",
		choices = {
			"Someone told me that I can get a potion that can cure all illnesses here.",
			"Help! I'm lost!",
			"I was patrolling.",
		},
		answer = 2,
		wrong = {
			[0] = "A potion to cure all illnesses? Muahaha! No such thing exists! Keep dreaming, keep dreaming.",
			[1] = "WHY ARE THERE SO MANY PEOPLE IN HERE?! This isn't a maze! Why do people always get lost and disturb me!?",
		},
	},
	{
		text = "Patrolling! Yes, yes, very important, very important. I recently had an intruder sneak in my Laboratory, where I'm creating a new weapon that'd knock your socks off. I blame the unreliable guards the bosses upstairs hired.",
		choices = {
			"An intruder?! You need to beef up security!",
			"An intruder? Is the intruder alright?!",
			"An intruder?! Um... What's an intruder?",
		},
		answer = 0,
		wrong = {
			[1] = "I think you meant to ask if the GUARD is okay...right?",
			[2] = "An intruder. A person who enters without authorization. Got it?",
		},
	},
	{
		text = "They certainly do! They spend so much money hiring unreliable HUMANS, when they should be giving ME the money to build patrol robots. Yes, patrol robots. Argh, I wish I had enough money to research those.",
		choices = {
			"Then allow me to patrol for you.",
			"Bosses can be sooo stingy.",
			"At least you get some financial support. They don't give me a single dime...",
		},
		answer = 0,
		wrong = {
			[1] = "Alas, that is just the way of the world.",
			[2] = "Maybe if you possessed the mental acuity that I possess...",
		},
	},
	{
		text = "Oh, what a fantastic idea. Fantastically terrible. I am on to you. You want to steal my expensive equipment and ingredients. Maybe sell them on the black market, eh? This isn't the first time someone's 'volunteered' to 'patrol' for me.",
		choices = {
			"But there's nothing I WANT in your Laboratory.",
			"I just offered out of loyalty to you...",
			"Clever! Which brilliant person did that?",
		},
		answer = 1,
		wrong = {
			[0] = "Maybe there is, maybe there isn't. I'm taking no chances.",
			[2] = "I swear, if one more thief breaks into my lab...",
		},
	},
}

local function passQuiz(): boolean
	for _, question in questions do
		local picked = npc:askMenu(question.text, question.choices)
		if picked ~= question.answer then
			npc:sayOk(question.wrong[picked] or "Hmph. Get out of my sight.")
			return false
		end
	end
	return true
end

local function keyCardQuest(): Quest?
	local row = resistance.classOf(user.job)
	if row == nil or not resistance.isStarted(user, row.rescueQuest) then
		return nil
	end
	local quest = user:quest(row.keyCardQuest)
	if quest.state == resistance.kStarted or quest:canStart() then
		return quest
	end
	return nil
end

local quest = keyCardQuest()
if quest == nil then
	npc:sayOk("Muahahaha! The experiment is progressing flawlessly! Flawlessly! Now go away, I'm busy. Very busy.")
	return
end
if not user:canExchange({ [resistance.item.keyCard] = 1 }) then
	npc:sayOk("Hmph. Your pockets are stuffed full. Empty your Etc inventory before you bother me.")
	return
end
if not passQuiz() then
	return
end
if not npc:askAccept("Hmm, are you REALLY loyal? All right, then. I'll give you another chance. I mean, you ARE being loyal, right? So I'll just leave the patrol duty to you...") then
	npc:sayOk("If you don't want to, forget it. I'll send an Android to patrol for me.")
	return
end
if quest.state == resistance.kNotStarted and not quest:start() then
	return
end
if not quest:complete() then
	return
end
npc:sayOk("Here, take this #bNew Weapon Laboratory card key#k. The entrance to the New Weapon Laboratory is in Security System Laboratory 3. It's hidden, yes, very hidden, but every Black Wing should know where to find it. Check around to make sure it's free of intruders. Who knows? A little #rrat#k might be hiding somewhere. Muahaha.")
