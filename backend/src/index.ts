import type { Env } from './env';
import { ApiError, errorResponse } from './http';
import { route } from './router';

export default {
  async fetch(request: Request, env: Env): Promise<Response> {
    try {
      return await route(request, env);
    } catch (error) {
      if (error instanceof ApiError) return errorResponse(error.code, error.headers);
      // The name only: a message can quote the request, and requests carry passwords.
      console.error('unhandled error:', error instanceof Error ? error.name : typeof error);
      return errorResponse('internal');
    }
  },
} satisfies ExportedHandler<Env>;
