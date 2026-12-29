// The Worker's bindings and variables (wrangler.jsonc).
import type { AuthGuard } from './guard';

export interface Env {
  GUARD: DurableObjectNamespace<AuthGuard>;
  DB: D1Database;
  ALLOWED_ORIGIN?: string;
}
