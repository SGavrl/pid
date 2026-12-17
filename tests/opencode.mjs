// Load the actual dependency-free plugin with mock V1 and V2 host callbacks.
// Use a private ephemeral UDP listener so this test cannot update a user's pid.
import { createSocket } from "node:dgram"
import { readFileSync } from "node:fs"
import { once } from "node:events"
import assert from "node:assert/strict"

const listener = createSocket("udp4")
listener.bind(0, "127.0.0.1")
await once(listener, "listening")
const original = readFileSync("companion/src/opencode.js", "utf8")
const code = original.replace(', 47431, "127.0.0.1"', ', ' + listener.address().port + ', "127.0.0.1"')
assert.notEqual(code, original)
const { default: plugin } = await import("data:text/javascript;base64," + Buffer.from(code).toString("base64"))
const captures = []
async function check(send, session, state, op, project) {
  const response = once(listener, "message", { signal: AbortSignal.timeout(3000) })
  await send()
  const [payload] = await response
  assert(!payload.toString().includes("private"))
  const event = JSON.parse(payload)
  assert.deepEqual([event.provider, event.session, event.state, event.operation, event.project],
                   ["OpenCode", session, state, op, project])
  captures.push(event)
}
const hooks = {}
const domain = { hook: async (name, callback) => { hooks[name] = callback } }
const cleanup = await plugin.setup({
  session: domain, tool: domain, location: { project: { directory: "/private/pine" } }
})
const v2 = { sessionID: "v2", input: "private", tool: "read", kind: "primary" }
for (const [key, state, op] of [
  ["prompt", "working", "Turn"], ["execute.before", "reading", "Files"],
  ["model.request", "working", "Model"], ["experimental.idle", "idle", "Session"]
]) {
  await check(() => hooks[key](v2), "v2", state, op, "pine")
}
hooks["model.request"]({ ...v2, kind: "title", sessionID: "not-a-turn" })
await check(() => hooks["model.request"](v2), "v2", "working", "Model", "pine")
assert.equal(captures.at(-1).operation, "Model")
cleanup()

const v1 = await plugin.server({directory: "/private/maple"})
const e = {sessionID: "v1", tool: "grep", input: "private"}
const emit = (type, extra) => v1.event({event: {type, properties: {...e, ...extra}}})
await check(() => v1["chat.message"](e), "v1", "working", "Turn", "maple")
await check(() => v1["tool.execute.before"](e), "v1", "reading", "Files", "maple")
await check(() => emit("permission.asked"), "v1", "waiting", "Permission", "maple")
await check(() => emit("permission.replied"), "v1", "thinking", "Tool", "maple")
assert.equal(captures.at(-1).inferred, true)
await check(() => emit("session.idle"), "v1", "idle", "Session", "maple")
await check(() => emit("session.error", {error:{name:"MessageAbortedError"}}), "v1", "idle", "Interrupted", "maple")
await check(() => emit("session.created", {info:{id:"child",parentID:"v1"}}), "child", "unknown", "Task", "maple")
assert.equal(captures.at(-1).parent, "v1")
await check(() => emit("permission.asked"), "v1", "waiting", "Permission", "maple")
await v1.dispose()
listener.close()
console.log(process.argv.includes("--json") ? JSON.stringify(captures) : "OpenCode V1 and V2 adapter fixtures OK")
