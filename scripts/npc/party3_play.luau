--!strict
-- Chamberlain Eak (2013001): the hints, checks and hand-ins of every Remnant of the Goddess stage, the way out,
-- and in On the Way Out 920011200 the way back to the Guest House
local orbisPq = require("lib/orbis_pq")

local field = orbisPq.field
local stage = orbisPq.stage
local item = orbisPq.item
local rules = orbisPq.rules

local run = user.partyQuest
if user.fieldId == field.wayOut or run == nil then
	local choice = npc:askMenu("Please help the goddess! Eek!", { "Back to the Guest House" })
	if choice == 0 then
		user:warp(field.guestHouse)
	end
	return
end

local state = run.state
local leaveChoice = "I want to leave"

local function cleared(index: number): boolean
	return type(state.cleared) == "table" and state.cleared[index] == true
end

local function signal(name: string)
	local after = user.partyQuest
	if after ~= nil then
		after:signal(name)
	end
end

-- A hint with the way out; true when the user stays
local function hint(text: string, choices: { string }?): number?
	local options = if choices ~= nil then table.clone(choices) else {}
	table.insert(options, leaveChoice)
	local choice = npc:askMenu(text, options)
	if choice == #options - 1 then
		orbisPq.askLeave(npc, user)
		return nil
	end
	return choice
end

local function preStage()
	hint(
		"I'm Eak. Eh! The Goddess Minerva sleeps above us, and her statue lies in pieces. Enter the portal at the bottom right and I will guide you through every floor."
	)
end

local function lounge()
	if cleared(stage.lounge) then
		hint("The music plays! Take the portal on the left to the Storage. Eek!")
		return
	end
	local choice = hint(
		"Seven boxes up high each hold four records. Drop the Goddess's record for today in front of the phonograph. Each record's description tells you its day.",
		{ "The records are gone" }
	)
	if choice == 0 then
		signal("lps")
		npc:sayOk("Let me look. Eek!")
	end
end

local function storage()
	if cleared(stage.storage) then
		hint("The cats are just right! Take the portal to the Walkway. Eek!")
		return
	end
	local line = orbisPq.storageTargetLine(state.storageTarget)
	local used = if type(state.storageResets) == "number" then state.storageResets else 0
	local text = `{line} Then tell me, and I will check. I can bring the cats back #b{rules.storageResets - used}#k more times.`
	if not run.isLeader then
		hint(`{text}\r\nYour party leader talks to me for the check.`)
		return
	end
	local choice = hint(text, { "Check the cats", "Bring the cats back" })
	if choice == 0 then
		signal("storage")
	elseif choice == 1 then
		if npc:askYesNo("Shall I bring every cat back? Eek!") then
			signal("storageReset")
		end
	end
end

local function walkway()
	if cleared(stage.walkway) then
		hint("You found every piece! Take the portal to On the Way Up. Eek!")
		return
	end
	local text = `The pixies stole the small pieces. Bring me #b{rules.smallPieces} #t{item.smallPiece}##k from the whole party.`
	if not run.isLeader then
		hint(`{text}\r\nYour party leader hands them to me.`)
		return
	end
	local choice = hint(text, { "Here are the pieces" })
	if choice == 0 then
		signal("pieces")
	end
end

local function wayUp()
	if cleared(stage.wayUp) then
		hint("The way is open! Take the portal to the Central Hall. Eek!")
		return
	end
	local pattern = if type(state.leverPattern) == "number" then state.leverPattern else 0
	local up = orbisPq.leversUp(pattern)
	hint(
		`One platform on each floor is right: press up on it and it lifts you, and it glows for your party. A wrong one drops you. At the top, #b{up} of the 3 switches#k must be up.`
	)
end

local function centralHall()
	if cleared(stage.garden) then
		local choice = hint(
			`Bring the #t{item.grassOfLife}# to the Goddess's statue!`,
			{ `We lost the #t{item.grassOfLife}#` }
		)
		if choice == 0 then
			signal("grass")
		end
		return
	end
	if cleared(stage.centralHall) then
		hint("The statue is whole, but the Goddess still sleeps. The Grass of Life grows in the Garden. Take the portal on the right.")
		return
	end
	local placed = if type(state.pieces) == "number" then state.pieces else 0
	hint(
		`Place the four pieces of the statue in its holes. Whoever holds a piece clicks its hole. Pieces placed: #b{placed} / {orbisPq.statuePieces}#k.`
	)
end

local function garden()
	if cleared(stage.garden) then
		local choice = hint(
			`Bring the #t{item.grassOfLife}# to the Goddess's statue in the Central Hall!`,
			{ `We lost the #t{item.grassOfLife}#` }
		)
		if choice == 0 then
			signal("grass")
		end
		return
	end
	local choice = hint(
		`The Nependeaths drop #t{item.strangeSeed}#s. Plant them in the pots. One pot holds something dark, and Papa Pixie follows it. Bring me the #t{item.evenStrangerSeed}#.`,
		{ `Here is the #t{item.evenStrangerSeed}#` }
	)
	if choice == 0 then
		signal("grass")
		npc:sayOk("Let me see. Eek!")
	end
end

local fieldId = user.fieldId
if fieldId == field.preStage then
	preStage()
elseif fieldId == field.lounge then
	lounge()
elseif fieldId == field.storage then
	storage()
elseif fieldId == field.walkway then
	walkway()
elseif fieldId == field.wayUp then
	wayUp()
elseif fieldId == field.centralHall then
	centralHall()
elseif fieldId == field.garden then
	garden()
else
	hint("I'm counting on you! Eek!")
end
