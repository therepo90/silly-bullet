export const HTTP_STATUS = {
  Ok: 200,
  Created: 201,
  Accepted: 202,
  NoContent: 204,
  BadRequest: 400,
  Unauthorized: 401,
  Forbidden: 403,
  NotFound: 404,
  TooManyRequests: 429,
  InternalError: 500,
  Unavailable: 503,
} as const;
export type HttpStatus = (typeof HTTP_STATUS)[keyof typeof HTTP_STATUS];

/** An error whose message may be shown to the client. */
export class HttpError extends Error {
  public constructor(
    public readonly status: HttpStatus,
    message: string,
    /** For the app to act on, where the status alone is not enough. */
    public readonly code?: string,
  ) {
    super(message);
  }
}
