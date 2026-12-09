// ============================================================================
// hokka.ts — manual Pi-Bolt 1.7.0 adapter for the local fixture judge queue
// WHY: Expose queue controls without granting a model write access to GitHub.
// WHERE: /hokka -> judges/coordinator.py. No automatic work or model calls.
// MONOGRAPH: [M:I8] [M:I10]
// ============================================================================
import type { ExtensionAPI } from "@earendil-works/pi-coding-agent";

// Registers only explicit operator commands against the current checkout.
export default function hokka(pi: ExtensionAPI) {
  pi.registerCommand("hokka", {
    description: "Local fixture queue: enqueue, run, status, pause or resume",
    handler: async (args, ctx) => {
      const action = args.trim() || "status";
      if (!["enqueue", "run", "status", "pause", "resume"].includes(action)) {
        ctx.ui.notify("Usage: /hokka [enqueue|run|status|pause|resume]", "warning");
        return;
      }
      const command = ["judges/coordinator.py", action];
      if (action === "enqueue") command.push("gate-self-test");
      const result = await pi.exec("python3", command, { cwd: ctx.cwd, timeout: 25000, maxBuffer: 65536 });
      ctx.ui.notify((result.stdout + result.stderr).trim() || "OK", result.code ? "error" : "info");
    },
  });
}
