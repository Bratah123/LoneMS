--!strict
return {
	fields = { 930020000, 930020001 },
	returnField = 300000000,
	timeLimit = 1200,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if user:quest(25648).state ~= 2 then instance:finish() return end
		if instance.state.cleared == true then
			local quest = user:quest(25649)
			if quest.state == 1 then
				quest:setRecord("1")
				if not quest:complete() then
					user:message("Speak to Guwaru to claim your reward.")
				end
			end
		elseif fieldId == 930020000 and instance.state.spawned == nil then
			instance.state.spawned = true
			instance:spawnMobs(fieldId, 9300531, 150, 150, 5)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == 9300531 and instance:mobCount(fieldId, templateId) == 0 then
			instance.state.cleared = true
			instance:setTimer("clear", 1)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "clear" then instance:warpAll(930020001) end
	end,
}
