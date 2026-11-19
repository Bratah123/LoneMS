--!strict
-- Claudine (2151003) in the Secret Plaza: Mysterious Invitation (23010) and the 4th job roundup and rescue
local resistance = require("lib/resistance")
local demonJob = require("lib/demon_advancement")

local kNotStarted = resistance.kNotStarted
local kStarted = resistance.kStarted

-- Quest.wz Say 23010 end: the Resistance's welcome
local function welcome(quest: Quest)
	if user:hasItem(resistance.item.invitation) then
		npc:sayOk(`You didn't use your #t{resistance.item.invitation}# before coming here? I can't complete the quest for you then. Please use or throw away the #b#t{resistance.item.invitation}# so that you no longer have it#k.`)
		return
	end
	resistance.talk(npc, {
		"Welcome, #h #! Surprised to see me? Well, don't be. We've all been waiting for you... Look around. You'll see a lot of faces you recognize.",
		`Yes, we're all part of the #b#m{resistance.field.edelstein}# Resistance#k. We live normal lives in town and we pretend to be subservient and meek, but we're actually preparing to fight. The Headmaster is our training instructor.`,
		"Now, I don't think anyone has explained to you who our enemies are, though I'm sure you've seen them around. They wear black robes and they're called the #rBlack Wings#k. They've come to Edelstein to steal our resources...and our freedom.",
		"We pretend to obey the Black Wings. Things are safer that way. But here, in secret, some citizens of Edelstein are preparing to fight them. We protect young residents like you by keeping you in the dark.",
		"But we never planned to keep it a secret for you forever. So since you've found out about the Black Wings anyway, we'd like to invite you to join the Resistance.",
		"But take heed. Once you join the Resistance, you will encounter endless challenges and danger. You will struggle. You could give it your all and sacrifice everything for Edelstein, and in the end...we may fail. We may not be able to defeat the Black Wings.",
		"But the people you see here, we've chosen this path because we believe it is the right thing to do. Freedom and peace are worth fighting for, even if we end up losing. That is what it means to be part of the Resistance.",
	})
	if not npc:askAccept("So, #h #...\r\nWill you join us in this dangerous venture?") then
		npc:sayOk("Take your time. The Resistance will be here when you are ready.")
		return
	end
	if not quest:complete() then
		return
	end
	resistance.talk(npc, {
		"I knew you wouldn't be able to resist this opportunity. Good, next you must choose your path. Think about your strengths and personality before you make a decision.",
		"Talk to each job instructor and listen carefully to their job descriptions before you #bchoose your path#k. Once you do, your new job instructor will advance you as an official member of the Resistance. Think of your job instructor as an extracurricular teacher.",
	})
	npc:sayOk("Come see me after you advance as an official member of the Resistance. I will then explain to you the required training and missions you will receive.")
end

-- The class's roundup call ends here with a plain act, then its rescue quest (Quest.wz Say 23043 and 23044)
local function roundup(row: resistance.ResistanceClass): boolean
	local call = user:quest(row.fourthJobCall)
	if call.state == kStarted then
		npc:sayNext("#h #! I've been waiting for you! I'm sure you've realized by now that your job instructor isn't here. Your instructor was sent on a mission and we've lost all contact...")
		if not call:complete() then
			return true
		end
	end
	local rescue = user:quest(row.rescueQuest)
	if rescue.state == kNotStarted and rescue:canStart() then
		if not user:canExchange({ [row.returnScroll] = 1 }) then
			npc:sayOk("I have something you will need, but make some room in your Etc inventory first.")
			return true
		end
		local instructor = `#p{row.instructor}#`
		if resistance.offer(npc, rescue, {
			`We got word that the mad scientist #p{resistance.npc.gelimer}# was creating a new weapon for the Black Wings. {instructor}'s mission was to investigate that weapon.`,
			`I know for sure that {instructor} successfully entered the Mine disguised as a Black Wing, and even got into the Laboratory where the new weapon is being developed. But we lost all contact shortly after that.`,
		}, `We never thought someone as skilled as {instructor} could disappear like that. But we can't sit here and do nothing! We must find your instructor. That's where you come in...`, `Yes, I understand your fear. If even {instructor}, your own job instructor, couldn't finish the mission... But I have confidence in you!`) then
			resistance.talk(npc, {
				`I won't lie to you. This mission won't be easy. It could even cost you your very life... But I think you're the only one who can rescue {instructor}.`,
				`What I just gave you is a #t{row.returnScroll}# that allows you to return to our Underground Base. It's valuable and we don't hand them out often, but this is an emergency. Find {instructor} and use this to return to us.`,
			})
			npc:sayOk(`Like {instructor}, you should #bdisguise yourself as a Black Wing to enter the Mine and approach #p{resistance.npc.gelimer}##k to find out which lab the weapon's being developed in. Once there, you should be able to track down {instructor}... Good luck!`)
		end
		return true
	end
	if rescue.state == kStarted then
		npc:sayOk(`Haven't you gone to the Mine to find #p{row.instructor}# yet? #bDisguise yourself as a Black Wing to enter the Mine and approach #p{resistance.npc.gelimer}##k to find out which Laboratory the weapon development is taking place in.`)
		return true
	end
	return false
end

if demonJob.claudine(npc, user) then
	return
end
local invitation = user:quest(resistance.quest.invitation)
if invitation.state == kStarted then
	welcome(invitation)
	return
end
local row = resistance.classOf(user.job)
if row ~= nil and roundup(row) then
	return
end
if user.job == resistance.job.citizen and invitation.state == resistance.kCompleted then
	npc:sayOk("Talk to each job instructor here and #bchoose your path#k. Your new instructor will make you an official member of the Resistance.")
	return
end
local movement = user:quest(1800)
if movement.state == kStarted and movement:complete() then
	npc:sayOk("Thank you for coming. We have news from Gelimer's laboratory.")
	return
end
if user:questState(1801) == kStarted and user:quest(1801).record ~= "end" then
	if npc:askYesNo("Would you like to see what happened in Gelimer's laboratory?") then
		user:warp(957020001)
	end
	return
end
npc:sayOk("Patients by day, the Resistance by night. Don't tell anyone in town, all right?")
