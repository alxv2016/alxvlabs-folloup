import { defineConfig } from "vite"
import { mockApi } from "./mock/plugin.ts"

// The page builds to relative, hashed files in dist/, which the firmware embeds gzipped (WEB_PORTAL §4). The mock API
// is a dev-server middleware only: `apply: "serve"` keeps it out of the build.
export default defineConfig({
  base: "./",
  build: { assetsInlineLimit: 0, cssCodeSplit: false },
  plugins: [mockApi()],
})
