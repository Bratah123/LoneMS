--!strict
-- Heracle (2010007), the guild headquarters. The client has no disband,
-- capacity, rename or ranking request, so they go through here

local kMasterGrade = 1
local kCreateMoney = 5000000
local kMarkMoney = 5000000
local kCapacityMoney = 500000
local kCapacityStep = 10

local choices = {
	"Create a guild",
	"Disband my guild",
	"Change the guild emblem",
	"Increase the guild's member limit",
	"Rename my guild",
	"See the guild rankings",
}
local choice = npc:askMenu("What would you like to do?", choices)

local function isMaster(): boolean
	return user.guildId ~= 0 and user.guildGrade == kMasterGrade
end

if choice == 0 then
	if user.guildId ~= 0 then
		npc:sayOk("You are already in a guild. Leave it before you create one.")
		return
	end
	if user.money < kCreateMoney then
		npc:sayOk(`Creating a guild costs #b{kCreateMoney} mesos#k.`)
		return
	end
	user:openGuildCreate()
elseif choice == 1 then
	if not isMaster() then
		npc:sayOk("Only a guild master can disband a guild.")
		return
	end
	if npc:askYesNo("Do you really want to disband your guild? This cannot be undone.") then
		user:disbandGuild()
	end
elseif choice == 2 then
	if not isMaster() then
		npc:sayOk("Only a guild master can change the guild emblem.")
		return
	end
	if user.money < kMarkMoney then
		npc:sayOk(`Changing the guild emblem costs #b{kMarkMoney} mesos#k.`)
		return
	end
	user:openGuildMark()
elseif choice == 3 then
	local refusal = user:checkGuildCapacity()
	if refusal == "notGuildMaster" then
		npc:sayOk("Only a guild master can increase the member limit.")
		return
	elseif refusal == "guildFull" then
		npc:sayOk("Your guild cannot hold any more members.")
		return
	elseif refusal == "notEnoughMoney" then
		npc:sayOk(`Adding #b{kCapacityStep}#k member slots costs #b{kCapacityMoney} mesos#k.`)
		return
	elseif refusal ~= "" then
		npc:sayOk("I cannot do that right now.")
		return
	end
	local limit = user.guildMaxMembers + kCapacityStep
	if npc:askYesNo(`For #b{kCapacityMoney} mesos#k your guild can hold #b{limit}#k members. Go ahead?`) then
		if user:increaseGuildCapacity() ~= "" then
			npc:sayOk("I cannot do that right now.")
		end
	end
elseif choice == 4 then
	if not isMaster() then
		npc:sayOk("Only a guild master can rename a guild.")
		return
	end
	local name = npc:askText("What should your guild be called?", "", 4, 12)
	local refusal = user:changeGuildName(name)
	if refusal == "invalidName" then
		npc:sayOk("That name cannot be used.")
	elseif refusal ~= "" then
		npc:sayOk("I cannot do that right now.")
	end
else
	user:showGuildRanking()
end
