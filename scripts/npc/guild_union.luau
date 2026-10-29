--!strict
-- Lenario (2010009), the Guild Union manager. The client has no create,
-- disband, rename or capacity request, so they all go through here

local kCreateMoney = 5000000
local kCapacityMoney = 1000000
local kMaxGuilds = 5
local kNameMinLength = 4
local kNameMaxLength = 12
local kNoticeMaxLength = 100

local refusals: { [string]: string } = {
	notGuildMaster = "Only a guild master can do that.",
	inAlliance = "Your guild is already in an alliance.",
	needPartner = "Come with the master of one other guild, the two of you alone in a party and standing here.",
	partnerInAlliance = "The other guild is already in an alliance.",
	notEnoughMoney = "You do not have enough mesos.",
	invalidName = "That name cannot be used. Use 4 to 12 letters or numbers.",
	notAllianceMaster = "Only the alliance master can do that.",
	allianceFull = `An alliance cannot hold more than {kMaxGuilds} guilds.`,
	unavailable = "That is not possible right now.",
}

local function sayRefusal(refusal: string): boolean
	if refusal == "" then
		return false
	end
	npc:sayOk(refusals[refusal] or refusals.unavailable)
	return true
end

local choices = {
	"Form a guild alliance",
	"Raise the number of guilds",
	"Rename the alliance",
	"Change the alliance notice",
	"Disband the alliance",
}
local choice = npc:askMenu("I manage the Guild Union. What would you like to do?", choices)

if choice == 0 then
	if sayRefusal(user:checkAllianceCreate()) then
		return
	end
	if not npc:askYesNo(`Forming an alliance costs #b{kCreateMoney} mesos#k. Do you want to go on?`) then
		return
	end
	local name = npc:askText("Enter the name of the new alliance.", "", kNameMinLength, kNameMaxLength)
	sayRefusal(user:createAlliance(name))
elseif choice == 1 then
	if sayRefusal(user:checkAllianceCapacity()) then
		return
	end
	local question = `The alliance holds {user.allianceMaxGuilds} guilds. One more costs #b{kCapacityMoney} mesos#k. Go on?`
	if npc:askYesNo(question) then
		sayRefusal(user:increaseAllianceCapacity())
	end
elseif choice == 2 then
	if user.allianceId == 0 then
		npc:sayOk("You are not in an alliance.")
		return
	end
	local name = npc:askText("Enter the new name of the alliance.", user.allianceName, kNameMinLength, kNameMaxLength)
	sayRefusal(user:changeAllianceName(name))
elseif choice == 3 then
	if user.allianceId == 0 then
		npc:sayOk("You are not in an alliance.")
		return
	end
	local notice = npc:askText("Enter the alliance notice.", "", 0, kNoticeMaxLength)
	if not sayRefusal(user:setAllianceNotice(notice)) then
		npc:sayOk("The notice has been changed.")
	end
else
	if user.allianceId == 0 then
		npc:sayOk("You are not in an alliance.")
		return
	end
	if npc:askYesNo("Do you really want to disband the alliance? This cannot be undone.") then
		sayRefusal(user:disbandAlliance())
	end
end
