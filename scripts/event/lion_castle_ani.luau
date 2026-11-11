--!strict
return {
	fields = { 211061100 },
	returnField = 211061000,
	timeLimit = 1200,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if user:quest(3147).state == 0 and user:quest(3142).state == 0 then
			instance:finish()
		else
			user:message("Defeat Prison Guard Ani, collect his drops, then use the exit to return to the Fifth Tower.")
		end
	end,
}
