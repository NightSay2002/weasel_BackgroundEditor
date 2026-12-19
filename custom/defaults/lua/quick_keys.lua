local function dismiss(engine)
  engine:process_key(KeyEvent("Escape"))
end
return function(key,env)
  local ctx=env.engine.context
  if key:release() or not ctx:is_composing() then return 2 end
  local k=key.keycode
  local pred=ctx.input==""
  -- Leave BackSpace and Escape to Rime's predictor, which consumes both.
  if pred and (k==65293 or k==65421) and ctx:get_property("client_app")=="explorer.exe" then
    dismiss(env.engine)
    return 0
  end
  if key:ctrl() and (k==118 or k==86 or k==97 or k==65) then
    if not pred then ctx:commit() end
    if ctx:is_composing() then dismiss(env.engine) end
    return 0
  end
  if pred and (k==65505 or k==65506 or k==65535 or k==65471) then
    dismiss(env.engine)
    if k==65535 or k==65471 then return 0 end
  end
  return 2
end
