--!strict
-- Towards the Sky 2 (3759), complete script, Matada (2085000): Soaring for the races Act 3759 does not list
local dragonRider = require("lib/dragon_rider")

npc:sayNext("Whoa, you've brought it! Just hold on a minute, I'll make you the special potion.")
if not npc:askYesNo("Alrighty! Are you ready? I'll sprinkle this potion on you, and then you'll be able to fly!") then
	return
end
if not quest:complete() then
	return
end
local soaring = dragonRider.soaringSkill(user)
if user:skillLevel(soaring) == 0 and not user:teachSkill(soaring, 1, 1) then
	log(`[Quest] 3759: character {user.id} job {user.job} could not learn Soaring {soaring}`)
end
npc:sayOk(
	"You're all set to use the Soaring skill. Keep in mind you can only fly where there's Dragon energy, and the only such place I know is the Crimson Sky Dock."
)
