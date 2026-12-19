import 'reflect-metadata';
import { Container } from 'inversify';
import { AccountService } from './auth/account-service.ts';
import type { AccountRepository, CodeRepository, SessionRepository } from './auth/auth.models.ts';
import {
  PostgresAccountRepository,
  PostgresCodeRepository,
  PostgresSessionRepository,
} from './auth/postgres-auth.repository.ts';
import { SessionService } from './auth/session-service.ts';
import type { ServerConfig } from './config/config.models.ts';
import { Database } from './db/database.ts';
import { ApiServer } from './http/api-server.ts';
import { Metrics } from './http/metrics.ts';
import { HttpMailer } from './mail/http-mailer.ts';
import type { Mailer } from './mail/mail.models.ts';
import { MessageHub } from './messages/message-hub.ts';
import { MessageService } from './messages/message-service.ts';
import type { MessageRepository } from './messages/messages.models.ts';
import { PostgresMessageRepository } from './messages/postgres-message.repository.ts';
import { FcmPushSender } from './push/fcm-push-sender.ts';
import { PushService } from './push/push-service.ts';
import type { PushSender } from './push/push.models.ts';
import { TYPES } from './types.ts';
import { UploadTokenService } from './uploads/upload-token-service.ts';

/** The composition root. Tests rebind the repositories to fakes. */
export const createContainer = (config: ServerConfig): Container => {
  const container = new Container({ defaultScope: 'Singleton' });
  container.bind<ServerConfig>(TYPES.Config).toConstantValue(config);
  container.bind<Database>(TYPES.Database).to(Database);
  container.bind<AccountRepository>(TYPES.AccountRepository).to(PostgresAccountRepository);
  container.bind<CodeRepository>(TYPES.CodeRepository).to(PostgresCodeRepository);
  container.bind<SessionRepository>(TYPES.SessionRepository).to(PostgresSessionRepository);
  container.bind<MessageRepository>(TYPES.MessageRepository).to(PostgresMessageRepository);
  container.bind<Mailer>(TYPES.Mailer).to(HttpMailer);
  container.bind<AccountService>(TYPES.AccountService).to(AccountService);
  container.bind<SessionService>(TYPES.SessionService).to(SessionService);
  container.bind<MessageHub>(TYPES.MessageHub).to(MessageHub);
  container.bind<MessageService>(TYPES.MessageService).to(MessageService);
  container.bind<PushSender>(TYPES.PushSender).to(FcmPushSender);
  container.bind<PushService>(TYPES.PushService).to(PushService);
  container.bind<UploadTokenService>(TYPES.UploadTokenService).to(UploadTokenService);
  container.bind<Metrics>(TYPES.Metrics).to(Metrics);
  container.bind<ApiServer>(TYPES.ApiServer).to(ApiServer);
  return container;
};
