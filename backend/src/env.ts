// The Worker's bindings and variables (wrangler.jsonc).
export interface Env {
  DB: D1Database;
  ALLOWED_ORIGIN?: string;
}
