// Everything under /api/ on the game's own address goes to the account API Worker
// (backend/). The browser sees one origin, so the session cookie needs no CORS.
//
// API is a service binding, set per environment in the Pages project's settings
// (docs/accounts/SETUP.md). Without it the game's files are served as usual.

interface Context {
  request: Request;
  env: { API?: { fetch(request: Request): Promise<Response> } };
}

// The Worker sets its own headers. These are for the answer given when it can't be reached.
function unavailable(): Response {
  return new Response(
    JSON.stringify({ error: { code: 'unavailable', message: 'The service is unavailable.' } }),
    {
      status: 503,
      headers: {
        'Cache-Control': 'no-store',
        'Content-Type': 'application/json; charset=utf-8',
        'X-Content-Type-Options': 'nosniff',
      },
    },
  );
}

export async function onRequest({ request, env }: Context): Promise<Response> {
  if (!env.API) return unavailable();
  try {
    return await env.API.fetch(request);
  } catch {
    return unavailable();
  }
}
