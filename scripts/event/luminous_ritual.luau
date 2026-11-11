--!strict
return {
	fields = { 910600100 },
	returnField = 100040000,
	timeLimit = 600,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if user:quest(25584).state == 1 then
			user:quest(25583):setEx("enter", "1")
			user:message("This secluded place is suitable for the ritual. Use the Vampiric Lantern.")
		end
	end,
}
