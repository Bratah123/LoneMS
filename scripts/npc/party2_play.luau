--!strict
-- The ten Balloons of the Dimensional Schism (2040036-2040045) and Arturo (2040035): hints, the quiz, the bonus room, the way home
local ludibriumPq = require("lib/ludibrium_pq")

local field = ludibriumPq.field
local stage = ludibriumPq.stage

if user.fieldId == field.arturo then
	local choice = npc:askMenu("Your accomplishments will be remembered forever.", { "Back to the Guest House" })
	if choice == 0 then
		user:warp(field.guestHouse)
	end
	return
end

local run = user.partyQuest
if run == nil then
	npc:sayOk("I can help you out on many levels.")
	return
end

local state = run.state

local function askQuiz()
	if state.quizDone == true then
		npc:sayOk("You solved it! Take the portal above to face the gatekeeper.")
		return
	end
	local quiz = state.quiz
	if type(quiz) ~= "table" then
		if npc:askYesNo("Shall I give you a problem? Its answer is a number, and each of its digits is a box here.") then
			local after = user.partyQuest
			if after ~= nil then
				after:signal("quiz")
			end
			npc:sayOk("Read the problem above. Stand one person on each digit's box, then tell me.")
		end
		return
	end
	local choice = npc:askMenu(
		`{quiz.text}\r\nThe boxes are numbered 1 to 9.`,
		{ "We are standing on the answer", "A different problem" }
	)
	local after = user.partyQuest
	if after == nil then
		return
	end
	if choice == 0 then
		after:signal("answer")
	elseif choice == 1 then
		after:signal("quiz")
		npc:sayOk("Here is a new one. Read it above.")
	end
end

local function askBonus()
	if state.alisharDown ~= true then
		npc:sayOk("Defeat Alishar first! It waits on the right side of this place.")
		return
	end
	local choice = npc:askMenu(
		"You defeated Alishar and closed the Dimensional Crack! I can take your party to the bonus room.",
		{ "Go to the bonus room" }
	)
	if choice == 0 then
		local after = user.partyQuest
		if after ~= nil then
			after:signal("bonus")
		end
	end
end

local fieldId = user.fieldId
if fieldId == field.ratz then
	npc:sayOk("Ratz and Black Ratz from another dimension have come through. Eliminate all of them and the way up opens.")
elseif fieldId == field.doors then
	local cleared = if type(state.roomsCleared) == "number" then state.roomsCleared else 0
	npc:sayOk(
		`Monsters hide behind the five doors below. Clear every room and the way up opens. Rooms cleared: #b{cleared} / {#ludibriumPq.rooms}#k.`
	)
elseif fieldId == field.boxes then
	npc:sayOk(
		"One box in each row hides a portal. Stand on a box and press up: the right one glows and lifts you to the next row, a wrong one drops you to the bottom. The glowing boxes show the way for the rest of your party."
	)
elseif fieldId == field.rombad then
	npc:sayOk("Rombad has come from another dimension, and it calls Block Golems to its side. Eliminate all of them.")
elseif fieldId == field.quiz then
	if run.stage ~= stage.quiz then
		npc:sayOk("I can help you out on many levels.")
		return
	end
	askQuiz()
elseif fieldId == field.alishar then
	askBonus()
elseif fieldId == field.bonus then
	npc:sayOk("Break the boxes before the time runs out! Each one takes four hits.")
else
	npc:sayOk("I can help you out on many levels.")
end
