// One topic for programs: its lesson, what it costs, where it is used and its code in every language.
import type { APIRoute } from 'astro';
import { detail } from '../../../lib/agents';
import { topics, type Topic } from '../../../lib/catalog';

export function getStaticPaths() {
  return topics().map((topic) => ({ params: { id: topic.id }, props: { topic } }));
}

export const GET: APIRoute = ({ props, site }) =>
  new Response(JSON.stringify(detail(props.topic as Topic, site!.origin)), { headers: { 'Content-Type': 'application/json; charset=utf-8' } });
