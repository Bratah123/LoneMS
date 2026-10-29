--!strict
-- Shared ids of the explorer 3rd and 4th job advancement

local advancement = {}

advancement.item = {
	blackCharm = 4031059,
	heroicPentagon = 4031343,
	heroicStar = 4031344,
	veteranMedal = 1142109,
}

advancement.field = {
	chiefsResidence = 211000001,
	dimensionEntrance = 910540000,
	leafre = 240000000,
	manonsForest = 240020401,
	griffeysForest = 240020101,
}

advancement.mob = {
	manon = 8180000,
	griffey = 8180001,
}

-- The quest whose end demand is the Heroic Pentagon and the Heroic Star
advancement.fourthJobQuest = 1451

-- The Quest.wz 3rd job quests whose end demand is the Black Charm
advancement.thirdJobQuests = { 1431, 1432, 1433, 1435, 1436, 1437, 1439, 1440, 1442, 1443, 1445, 1446, 1447, 1448 }

-- The Dimensional World of each explorer branch (job / 100), 910540100-910540500
function advancement.dimensionField(job: number): number?
	local branch = job // 100
	if branch < 1 or branch > 5 then
		return nil
	end
	return advancement.field.dimensionEntrance + branch * 100
end

function advancement.hasThirdJobQuest(user: User): boolean
	for _, id in advancement.thirdJobQuests do
		if user:questState(id) == 1 then
			return true
		end
	end
	return false
end

return advancement
