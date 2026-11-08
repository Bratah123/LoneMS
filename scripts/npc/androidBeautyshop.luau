--!strict
-- Lauren (1012123), the Android Beautician in the Henesys hair salon (100000104)
-- The picks are free and come from the shown android's own Etc.wz costume lists

local robot = user:android()
if robot == nil then
	npc:sayOk("I only style androids. Come back with an android powered by a #bMechanical Heart#k.")
	return
end

local choice = npc:askMenu(`Hello! I'm Lauren, and I style androids. What should we change on #b{robot.name}#k?`, {
	"Its hairstyle",
	"Its face",
	"Its skin",
})

local current: number
local offered: { number }
local text: string
if choice == 0 then
	current, offered, text = robot.hair, robot.hairs, "Pick a new hairstyle for your android."
elseif choice == 1 then
	current, offered, text = robot.face, robot.faces, "Pick a new face for your android."
else
	current, offered, text = robot.skin, robot.skins, "Pick a new skin for your android."
end

local candidates: { number } = {}
for _, id in user:validLooks(offered) do
	if id ~= current then
		table.insert(candidates, id)
	end
end
if #candidates == 0 then
	npc:sayOk("Your android already has the only look I can offer there.")
	return
end

local chosen = npc:askAndroid(text, candidates)
if not user:setAndroidLook(chosen) then
	npc:sayOk("Something went wrong, so I left your android as it was.")
	return
end
npc:sayOk("All done! Your android looks wonderful.")
