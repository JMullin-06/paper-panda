// Responses. Every one leaves through json(), so none can miss a header.

export const SECURITY_HEADERS: Readonly<Record<string, string>> = {
  'Cache-Control': 'no-store',
  'Content-Security-Policy': "default-src 'none'; frame-ancestors 'none'",
  'Referrer-Policy': 'no-referrer',
  'Strict-Transport-Security': 'max-age=31536000',
  'X-Content-Type-Options': 'nosniff',
};

// The whole list of errors, with fixed wording: nothing from an exception reaches a client.
// Endpoints add theirs as they arrive (docs/accounts/API.md).
export const ERRORS = {
  invalid_request: [400, 'The request was not valid.'],
  forbidden: [403, 'The request was refused.'],
  invalid_credentials: [401, 'Wrong username or password.'],
  unauthenticated: [401, 'Please log in.'],
  username_taken: [409, 'That username is taken.'],
  session_changed: [409, 'You are now logged in differently.'],
  rate_limited: [429, 'Too many attempts. Try again later.'],
  not_found: [404, 'Not found.'],
  method_not_allowed: [405, 'Method not allowed.'],
  too_large: [413, 'The request is too large.'],
  unsupported_type: [415, 'The request must be JSON.'],
  internal: [500, 'Something went wrong.'],
  not_implemented: [501, 'Not available yet.'],
  unavailable: [503, 'The service is unavailable.'],
} as const;

export type ErrorCode = keyof typeof ERRORS;

export function json(status: number, body: unknown, headers: Record<string, string> = {}): Response {
  return new Response(JSON.stringify(body), {
    status,
    headers: { ...SECURITY_HEADERS, 'Content-Type': 'application/json; charset=utf-8', ...headers },
  });
}

export function noContent(headers: Record<string, string> = {}): Response {
  return new Response(null, { status: 204, headers: { ...SECURITY_HEADERS, ...headers } });
}

export function errorResponse(code: ErrorCode, headers: Record<string, string> = {}): Response {
  const [status, message] = ERRORS[code];
  return json(status, { error: { code, message } }, headers);
}

/** Thrown anywhere below the router; becomes the matching response. */
export class ApiError extends Error {
  constructor(readonly code: ErrorCode, readonly headers: Record<string, string> = {}) {
    super(code);
  }
}
