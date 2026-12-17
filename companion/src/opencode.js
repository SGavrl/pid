// Local OpenCode plugin. The V1 and V2 loaders share this plain JS entrypoint.
// No third-party JS imports, prompt fields, tool arguments or provider calls.
import { createSocket } from "node:dgram"
import { basename } from "node:path"

function reporter(directory) {
  const project = typeof directory === "string" ? basename(directory).slice(0, 60) : ""
  // One unreferenced UDP socket per plugin instance. A missing companion
  // or a disabled socket must never fail the agent's hook.
  let udp
  function report(session, state, operation, parent = "", inferred = false) {
    if (typeof session !== "string" || !session || session.length > 192) return
    try {
      if (!udp) {
        udp = createSocket("udp4")
        udp.on("error", () => {})
        udp.unref()
      }
      const event = { provider: "OpenCode", session, state, operation, parent,
        inferred, project, time: Date.now() }
      udp.send(JSON.stringify(event), 47431, "127.0.0.1", () => {})
    } catch {}
  }
  function tool(e) {
    if (["read", "grep", "glob"].includes(e.tool)) report(e.sessionID, "reading", "Files")
    else report(e.sessionID, "working", "Tool")
  }
  function close() {
    try { udp?.close() } catch {}
    udp = undefined
  }
  return { report, tool, close }
}

export default {
  id: "pid",

  // V2 Promise plugin API. Ignore background title and summary generation.
  async setup(ctx) {
    const { report, tool, close } = reporter(ctx.location?.project?.directory || ctx.location?.directory)
    await ctx.session.hook("prompt", e => { report(e.sessionID, "working", "Turn") })
    await ctx.session.hook("model.request", e => {
      if (!e.kind || e.kind === "primary") report(e.sessionID, "working", "Model")
    })
    await ctx.tool.hook("execute.before", tool)
    await ctx.session.hook("experimental.idle", e => {
      report(e.sessionID, "idle", "Session")
      for (const job of e.background ?? []) {
        if (job.kind === "subagent") report(job.childSessionID, "unknown", "Task", job.sessionID)
      }
    })
    return close
  },

  // V1 clients supporting the object entrypoint call server() instead.
  async server(ctx) {
    const { report, tool, close } = reporter(ctx.directory)
    return {
      "chat.message": async e => { report(e.sessionID, "working", "Turn") },
      "tool.execute.before": async e => { tool(e) },
      event: async ({ event }) => {
        const p = event?.properties
        if (!p) return
        switch (event.type) {
          case "session.created":
            if (p.info?.parentID) report(p.info.id, "unknown", "Task", p.info.parentID)
            break
          case "permission.asked":
            report(p.sessionID, "waiting", "Permission")
            break
          case "permission.replied":
            report(p.sessionID, "thinking", "Tool", "", true)
            break
          case "session.error":
            if (p.error?.name === "MessageAbortedError") report(p.sessionID, "idle", "Interrupted")
            else if (p.error) report(p.sessionID, "error", "Turn")
            break
          case "session.idle":
            report(p.sessionID, "idle", "Session")
            break
        }
      },
      dispose: async () => { close() }
    }
  }
}
