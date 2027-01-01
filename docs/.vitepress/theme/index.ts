import DefaultTheme from 'vitepress/theme'
import type { Theme } from 'vitepress'
import CellLab from './CellLab.vue'
import './style.css'

export default {
  extends: DefaultTheme,
  enhanceApp({ app }) {
    app.component('CellLab', CellLab)
  }
} satisfies Theme
