## Discord (opcional)

1. En cada canal: Editar canal → Integraciones → Webhooks → Nuevo webhook → Copiar URL.
2. Workers & Pages → tu Worker → Settings → Variables and Secrets: añade como **Secret** las que quieras usar: `DISCORD_DAILY_ENTRIES`, `DISCORD_WEEKLY_ENTRIES`, `DISCORD_DAILY_TOP`, `DISCORD_WEEKLY_TOP`. Nunca las pongas en el repositorio.
3. Settings → Triggers → Cron Triggers: `5 0 * * *` (top 10 diario) y `10 0 * * MON` (top 10 semanal). Las horas son UTC.
4. Edit code: pega el `worker.js` nuevo y pulsa Deploy.

Canal de actualizaciones (sin código): webhook del canal + `/github` al final, en GitHub → Settings → Webhooks, `application/json`, eventos Pushes, Pull requests y Releases.
