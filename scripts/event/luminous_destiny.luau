--!strict
return {
	fields = { 910142090, 910142100, 910142110, 910142120 },
	returnField = 101000100,
	timeLimit = 1200,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if user:quest(25659).state ~= 2 then instance:finish() return end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == 9300534 and fieldId == 910142090 and instance:mobCount(fieldId, templateId) == 0 then
			instance:setTimer("clear", 1)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "clear" then instance:warpAll(910142100) end
	end,
}
