import { defineConfig, devices } from "@playwright/test"

// The portal walked on the mock API before the unit (WEB_WALK §3): a phone's width in light and in dark, the dev
// server with the mock started first, and a trace, a screenshot and a video kept for every failure. The Mac's own
// Chrome runs it, so no browser is downloaded.
const phone = { ...devices["iPhone 13"], defaultBrowserType: "chromium" as const, channel: "chrome" }

export default defineConfig({
  testDir: "tests",
  fullyParallel: true,
  forbidOnly: !!process.env.CI,
  // verify.py runs the walk beside the firmware build and the simulator, so the Mac is loaded: a state the mock answers
  // in milliseconds alone took over the default 5 s to read there once (run 13, 2026-12-22). A wait still fails a
  // state that never comes.
  expect: { timeout: 15_000 },
  reporter: [["list"], ["html", { open: "never", outputFolder: "test-report" }]],
  use: {
    baseURL: "http://localhost:5189",
    trace: "retain-on-failure",
    screenshot: "only-on-failure",
    video: "retain-on-failure",
  },
  projects: [
    { name: "light", use: { ...phone, colorScheme: "light" } },
    { name: "dark", use: { ...phone, colorScheme: "dark" } },
  ],
  // `npm run dev`, not vite alone, so predev writes the dictionaries the page imports first.
  webServer: [{ command: "npm run dev -- --port 5189 --strictPort", url: "http://localhost:5189", reuseExistingServer: false }],
})
