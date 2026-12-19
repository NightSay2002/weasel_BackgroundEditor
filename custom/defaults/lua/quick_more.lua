local M = {}
local extra
function M.init(env)
  if not extra then
    extra = {}
    local file = assert(io.open(rime_api.get_shared_data_dir() .. "/quick_hk.tsv","rb"))
    for line in file:lines() do
      local first, rest = line:match("^([^\t]+)\t([^\r\n]+)")
      if first then extra[first] = rest end
    end
    file:close()
  end
end
function M.func(input,env)
  local seen, base = {}, nil
  for cand in input:iter() do
    if cand.type == "prediction" then
      base = cand
      seen[cand.text] = true
    end
    yield(cand)
  end
  if not base then return end
  local last = env.engine.context.commit_history:latest_text() or ""
  local more = extra[last:sub(-3)]
  if more then
    for ch in more:gmatch("...") do
      if not seen[ch] then yield(Candidate("prediction",base.start,base._end,ch,"")) end
    end
  end
end
return M
