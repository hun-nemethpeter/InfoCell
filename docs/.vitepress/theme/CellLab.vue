<script setup lang="ts">
import { computed } from 'vue'
import { useData, withBase } from 'vitepress'

const props = withDefaults(defineProps<{
  example?: 'Get' | 'Call' | 'RecursiveCall'
}>(), { example: 'Get' })
const { lang } = useData()
const en = computed(() => lang.value.startsWith('en'))
const file = computed(() => withBase('/lab/OpActivator.' + (en.value ? 'en' : 'hu') + '.html'))
const url = computed(() => file.value + (props.example === 'Get' ? '' : '#' + props.example))
</script>

<template>
  <section class="cell-lab">
    <div class="lab-links">
      <strong>op::{{ example === 'RecursiveCall' ? 'Call · factorial(5)' : example }}</strong>
      <a :href="file" download>{{ en ? 'Download HTML' : 'HTML letöltése' }}</a>
      <a :href="url" target="_blank" rel="noopener">
        {{ en ? 'Open in new tab' : 'Megnyitás új lapon' }} <span aria-hidden="true">↗︎</span>
      </a>
    </div>
    <!-- Force a fresh page for a new example. The editor reads the hash on startup. -->
    <iframe :key="url" :src="url" :title="'InfoCell · ' + example" allowfullscreen></iframe>
  </section>
</template>
