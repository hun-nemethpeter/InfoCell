import { defineConfig } from 'vitepress'

// configure-pages returns "/InfoCell" for project hosting and "" for a root site.
const base = (process.env.PAGES_BASE_PATH ?? '/InfoCell').replace(/\/+$/, '') + '/'
const editLink = 'https://github.com/hun-nemethpeter/InfoCell/edit/master/docs/:path'
export default defineConfig({
  base,
  title: 'InfoCell',
  description: 'Az InfoCell C++ motorja lépésről lépésre, WebAssemblyvel.',
  head: [['link', { rel: 'icon', href: base + 'infocell.svg' }]],
  appearance: false,
  cleanUrls: false,
  themeConfig: {
    logo: '/infocell.svg',
    sidebar: false,
    aside: false,
    socialLinks: [{ icon: 'github', link: 'https://github.com/hun-nemethpeter/InfoCell' }]
  },
  locales: {
    root: {
      label: 'Magyar', lang: 'hu-HU',
      themeConfig: {
        nav: [
          { text: 'Get', link: '/' },
          { text: 'Call', link: '/call' },
          { text: 'Rekurzió', link: '/recursion' }
        ],
        editLink: { pattern: editLink, text: 'A leírás szerkesztése a GitHubon' },
        langMenuLabel: 'Nyelv'
      }
    },
    en: {
      label: 'English', lang: 'en-US',
      description: 'Run the InfoCell C++ engine step by step in WebAssembly.',
      themeConfig: {
        nav: [
          { text: 'Get', link: '/en/' },
          { text: 'Call', link: '/en/call' },
          { text: 'Recursion', link: '/en/recursion' }
        ],
        editLink: { pattern: editLink, text: 'Edit this guide on GitHub' }
      }
    }
  }
})
