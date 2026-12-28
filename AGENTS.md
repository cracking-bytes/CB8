# CB8 project workflow

- Use the existing origin at https://github.com/cracking-bytes/CB8.git. Verify the destination before pushing.
- Commit completed project changes to CB8 and push the working branch to origin. Respect any later user instructions. Never force-push.
- Stage only intended files. Review the staged diff and check for secrets, private data, local settings and generated files before every commit. Never commit API keys, credentials, personal focus lists or browser history.
- Run relevant tests and report anything that could not be verified. Keep the native app lightweight.
