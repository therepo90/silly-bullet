/** Injection tokens; everything is bound in container.ts. */
export const TYPES = {
  Config: Symbol.for('Config'),
  Database: Symbol.for('Database'),
  AccountRepository: Symbol.for('AccountRepository'),
  CodeRepository: Symbol.for('CodeRepository'),
  SessionRepository: Symbol.for('SessionRepository'),
  MessageRepository: Symbol.for('MessageRepository'),
  Mailer: Symbol.for('Mailer'),
  AccountService: Symbol.for('AccountService'),
  SessionService: Symbol.for('SessionService'),
  MessageHub: Symbol.for('MessageHub'),
  MessageService: Symbol.for('MessageService'),
  PushSender: Symbol.for('PushSender'),
  PushService: Symbol.for('PushService'),
  UploadTokenService: Symbol.for('UploadTokenService'),
  Metrics: Symbol.for('Metrics'),
  ApiServer: Symbol.for('ApiServer'),
} as const;
