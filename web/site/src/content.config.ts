import { defineCollection } from 'astro:content';
import { glob } from 'astro/loaders';

// Each topic's written lesson lives beside its catalog entry: catalog/<topic>/lesson.md
const lessons = defineCollection({
  loader: glob({
    pattern: '**/lesson.md',
    base: '../catalog',
    generateId: ({ entry }) => entry.replace(/\/lesson\.md$/, ''),
  }),
});

export const collections = { lessons };
