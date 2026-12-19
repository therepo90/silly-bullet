import { z } from 'zod';
import { HISTORY_KIND } from '../messages/messages.models.ts';

const MAX_TEXT_LENGTH = 100_000;
const MAX_PARTS = 5_000;
const MAX_PAGE = 200;
const DEFAULT_PAGE = 50;
const MAX_SEARCH_LENGTH = 200;

// What upload-api makes: folders and a name of these characters, none of them starting with a dot.
const FILE_ID = /^(?:[A-Za-z0-9_@+-][A-Za-z0-9._@+-]*\/)*[A-Za-z0-9_-][A-Za-z0-9._-]*$/;
const SHA256_HEX = /^[0-9a-f]{64}$/;
const CODE = /^\d{8}$/;
const MIN_PASSWORD_LENGTH = 10;
const MAX_PASSWORD_LENGTH = 200;

const size = z.number().int().nonnegative();

const attachment = z
  .object({
    name: z.string().min(1).max(255),
    mime: z.string().min(1).max(255),
    size,
    sha256: z.string().regex(SHA256_HEX),
    parts: z
      .array(z.object({ fileId: z.string().max(500).regex(FILE_ID), size }))
      .min(1)
      .max(MAX_PARTS),
  })
  .refine((file) => file.parts.reduce((sum, part) => sum + part.size, 0) === file.size, 'parts do not add up to size');

const email = z.string().trim().toLowerCase().max(254).pipe(z.email('This is not an e-mail address'));
const password = z.string().max(MAX_PASSWORD_LENGTH);
const newPassword = password.min(MIN_PASSWORD_LENGTH, `The password needs at least ${MIN_PASSWORD_LENGTH} characters`);
// People copy codes with spaces around or inside.
const code = z
  .string()
  .max(20)
  .transform((value) => value.replaceAll(' ', ''))
  .pipe(z.string().regex(CODE, 'The code has 8 digits'));
const device = { deviceId: z.uuid(), deviceName: z.string().trim().min(1).max(100) };

export const registerSchema = z.object({ email, password: newPassword });
export const verifySchema = z.object({ email, password, code, ...device });
export const loginSchema = z.object({ email, password, ...device });
export const requestResetSchema = z.object({ email });
export const resetPasswordSchema = z.object({ email, code, password: newPassword, ...device });

export const newMessageSchema = z
  .object({
    clientId: z.uuid(),
    text: z.string().max(MAX_TEXT_LENGTH).default(''),
    attachment: attachment.nullable().default(null),
  })
  .refine((message) => message.text.trim() !== '' || message.attachment !== null, 'a message needs text or a file');

export const historySchema = z.object({
  before: z.coerce.number().int().positive().optional(),
  kind: z.enum(HISTORY_KIND).optional(),
  search: z.string().trim().min(1).max(MAX_SEARCH_LENGTH).optional(),
  limit: z.coerce.number().int().positive().max(MAX_PAGE).default(DEFAULT_PAGE),
});

const position = z.coerce.number().int().nonnegative();
export const eventsSchema = z.union([z.object({ since: position }), z.object({ after: position })]);

export const messageIdSchema = z.object({ id: z.coerce.number().int().positive() });
export const editSchema = z.object({ text: z.string().max(MAX_TEXT_LENGTH) });
/** Null: this phone wants no notifications any more. */
export const pushTokenSchema = z.object({ token: z.string().min(1).max(4096).nullable() });
