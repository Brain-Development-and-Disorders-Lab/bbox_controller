import { defineConfig } from 'vite'
import react from '@vitejs/plugin-react'

export default defineConfig({
  plugins: [react()],
  base: './',
  define: {
    // Commit the dashboard is built from. The release workflow sets `BBOX_COMMIT`, other builds use `development`.
    __DASHBOARD_COMMIT__: JSON.stringify(process.env.BBOX_COMMIT || "development"),
  },
})
