--!strict
return {
	fields = { 300030310 },
	returnField = 300030300,
	timeLimit = 1200,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if user.level < 95 or user:quest(31229).state == 0 then instance:finish() end
	end,
}
