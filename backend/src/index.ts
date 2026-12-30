import type { Env } from './env';
import { ApiError, errorResponse } from './http';
import { route } from './router';

export { AuthGuard } from './guard';

export default {
  async fetch(request: Request, env: Env): Promise<Response> {
    try {
      return await route(request, env);
    } catch (error) {
      if (error instanceof ApiError) return errorResponse(error.code, error.headers, error.details);
      // The name only: a message can quote the request, and requests carry passwords.
      console.error('unhandled error:', error instanceof Error ? error.name : typeof error);
      // D1 being down or over its daily limit is worth retrying; say so.
      const database = error instanceof Error && error.message.startsWith('D1_');
      return errorResponse(database ? 'unavailable' : 'internal');
    }
  },
} satisfies ExportedHandler<Env>;
