import { defineConfig } from 'vitepress'

// configure-pages returns "/InfoCell" for project hosting and "" for a root site.
const base = (process.env.PAGES_BASE_PATH ?? '/InfoCell').replace(/\/+$/, '') + '/'
const editLink = 'https://github.com/hun-nemethpeter/InfoCell/edit/master/docs/:path'
export default defineConfig({
  base,
  title: 'InfoCell',
  lang: 'en-US',
  description: 'Run the InfoCell C++ engine step by step in WebAssembly.',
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
      label: 'English', lang: 'en-US',
      themeConfig: {
        nav: [
          { text: 'Get', link: '/' },
          { text: 'Call', link: '/call' },
          { text: 'Recursion', link: '/recursion' }
        ],
        editLink: { pattern: editLink, text: 'Edit this guide on GitHub' }
      }
    },
    hu: {
      label: 'Magyar', lang: 'hu-HU',
      description: 'Az InfoCell C++ motorja lépésről lépésre, WebAssemblyvel.',
      themeConfig: {
        nav: [
          { text: 'Get', link: '/hu/' },
          { text: 'Call', link: '/hu/call' },
          { text: 'Rekurzió', link: '/hu/recursion' }
        ],
        editLink: { pattern: editLink, text: 'A leírás szerkesztése a GitHubon' },
        langMenuLabel: 'Nyelv'
      }
    }
  }
})
