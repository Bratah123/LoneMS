--!strict
return {
	fields = { 910142060, 910142070 },
	returnField = 101000100,
	timeLimit = 1200,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if user:quest(25617).state ~= 1 then instance:finish() return end
		if instance.state.cleared == true then
			user:quest(25616):setEx("fight", "1")
			instance:finish()
		elseif fieldId == 910142070 and instance.state.spawned == nil then
			instance.state.spawned = true
			instance:spawnMobs(fieldId, 9300532, 100, -35, 3)
			instance:spawnMobs(fieldId, 9300533, 400, -35, 3)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if fieldId == 910142070 and instance.state.spawned == true and instance:mobCount(fieldId) == 0 then
			instance.state.cleared = true
			instance:setTimer("clear", 1)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "clear" then instance:warpAll(910142070) end
	end,
}
