--!strict
-- The Mirror of Desire's vision of 21302: Razor Sharp Cliff and the Black Crow's Domain, for one Aran
local aran = require("lib/aran")

-- Map.wz 914022200 life of the Thief Crow, which spawns once per copy
local crowX = -142
local crowY = 454

return {
	fields = { aran.field.razorSharpCliff, aran.field.blackCrowsDomain },
	returnField = aran.field.mirrorCave,
	-- Twenty minutes in the vision, then back to the Mirror Cave
	timeLimit = 20 * 60,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if fieldId ~= aran.field.blackCrowsDomain or not aran.isStarted(user, aran.quest.friendshipWithYeti) then
			return
		end
		if user:hasItem(aran.item.stolenRedJade) or instance:mobCount(fieldId, aran.mob.thiefCrow) > 0 then
			return
		end
		-- A crow killed before Tititi's quest started neither counted nor dropped the jade
		instance:spawnMobs(fieldId, aran.mob.thiefCrow, crowX, crowY)
	end,
}
