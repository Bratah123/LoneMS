--!strict
-- Ms. Appropriation (9010041): Part-Time Job (Alba) reward claim and info

local activityNames: { [number]: string } = {
	[1] = "Rest",
	[2] = "Herbalism",
	[3] = "Mining",
	[4] = "General Store",
	[5] = "Weapon & Armor Store",
}

local choice = npc:askMenu(
	"Hello! I'm Ms. Appropriation, and I handle #bPart-Time Job#k pay. What can I help you with?",
	{
		"Collect my Part-Time Job reward.",
		"Tell me about Part-Time Jobs.",
	}
)

if choice == 1 then
	npc:sayOk(
		"Here is how #bPart-Time Jobs#k work:\r\n\r\n"
			.. "- Any character at #blevel 30 or higher#k can start a job from the character select screen.\r\n"
			.. "- Up to #b3 characters per world#k can work at the same time, for up to #b6 hours#k.\r\n"
			.. "- Work time keeps running #bwhile you are offline#k, and a working character cannot log in until you end the job.\r\n"
			.. "- End the job after at least #b1 hour#k, then come talk to me in game to collect your pay!"
	)
	return
end

local state = user:albaState()
if state.phase ~= "completed" or #state.items == 0 then
	npc:sayOk("You have no Part-Time Job pay waiting.")
	return
end

local jobName = activityNames[state.activity] or "Part-Time Job"
local hourLabel = if state.hours == 1 then "1 hour" else `{state.hours} hours`
local header = `You completed #b{hourLabel}#k of #b{jobName}#k.`
if state.special then
	header ..= " You earned a #rSpecial Reward#k too!"
end

local lines = ""
for _, item in state.items do
	lines ..= `\r\n#v{item.id}# #b#t{item.id}##k x{item.count}`
end

if not npc:askYesNo(`{header}\r\n\r\nHere is your pay:{lines}\r\n\r\nWould you like to collect it now?`) then
	npc:sayOk("Come back whenever you're ready to collect your pay.")
	return
end

local result = user:claimAlbaReward()
if result == "claimed" then
	npc:sayOk("Here is your Part-Time Job pay. Keep up the good work!")
elseif result == "full" then
	npc:sayOk("Make room in your inventory and talk to me again.")
else
	npc:sayOk("You have no Part-Time Job pay waiting.")
end
