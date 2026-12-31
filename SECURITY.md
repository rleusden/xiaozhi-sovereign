# XiaoZhi Sovereign security policy

## Supported versions

The current main branch is the target for security fixes. Reports about older commits are welcome. Include the affected commit and whether the problem persists on main if you can check safely. There is no separate backport schedule or guaranteed response time.

This policy covers device firmware, the gateway, provisioning, update paths and provider adapters. Examples include a device receiving another session’s audio, an authentication check failing open or a provider key entering a diagnostic log. For operational controls see [gateway security](Docker-Gateway/SECURITY.md) and [trust boundaries](MyAI/security.md).

## Report a vulnerability privately

1. Open [Report a vulnerability](https://github.com/rleusden/xiaozhi-sovereign/security/advisories/new) while signed in. If the private form is unavailable, use a verified private contact listed by the maintainer on [GitHub](https://github.com/rleusden). If none is listed, open an issue titled “Private reporting channel requested” with no technical details. Wait for a private channel before sharing anything sensitive.
2. Include the affected component, commit, prerequisites, impact and a minimal reproduction with dummy data. Describe the expected boundary and what crossed it. Stop testing if you encounter someone else's data.
3. For an upstream service or SDK issue, use the vendor's private reporting process as well. Coordinate publication with the affected maintainers. Avoid public issues, forks and pull requests containing vulnerability details before a fix is available.

## Data and credentials

Follow the gateway secret-file layout in [Docker-Gateway/SECURITY.md](Docker-Gateway/SECURITY.md). Keep provider keys, device tokens, private keys, Wi-Fi credentials and licence data out of source, build output shared with others and logs. Treat flash dumps, provisioning QR codes and serial captures as sensitive.

If a secret leaked, revoke or rotate it immediately with the issuer. Invalidate affected sessions where possible. Record the exposure window and notify the maintainer privately using a redacted reference. Removing a commit alone cannot invalidate a leaked secret. Never send live credentials, raw recordings, packet captures or device identifiers, even in a private report.
