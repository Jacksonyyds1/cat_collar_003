# CLAUDE.md - AI Assistant Guide for cat_collar_003

## Repository Overview

**Project Name:** cat_collar_003
**Repository Owner:** Jacksonyyds1
**Current State:** Initial/Starter Repository
**Last Updated:** 2025-11-21

This repository is currently in its initial state with minimal content. This document serves as a comprehensive guide for AI assistants working on this codebase.

## Repository Structure

```
cat_collar_003/
├── .git/                 # Git version control
├── README.md            # Project documentation
└── CLAUDE.md            # This file - AI assistant guide
```

### Current Status
- **Initial commit only** - repository is ready for development
- **No source code yet** - awaiting project initialization
- **Clean working directory** - no pending changes

## Development Workflows

### Git Branch Strategy

**Primary Development Branch:**
- All development should occur on: `claude/claude-md-mi868m6xzl1jqyaq-01VBwjP43ECLUeJ2wNdqJsa6`
- Branch naming pattern: `claude/claude-md-{session-id}`
- **CRITICAL:** Only push to branches starting with `claude/` and matching the session ID

### Git Operations Best Practices

#### Pushing Changes
```bash
# Always use -u flag for first push
git push -u origin claude/claude-md-mi868m6xzl1jqyaq-01VBwjP43ECLUeJ2wNdqJsa6

# Retry logic for network failures:
# - Retry up to 4 times
# - Exponential backoff: 2s, 4s, 8s, 16s
```

#### Fetching/Pulling
```bash
# Fetch specific branch
git fetch origin <branch-name>

# Pull with retry logic
git pull origin <branch-name>
```

#### Committing
- Write clear, descriptive commit messages
- Focus on "why" rather than "what"
- Never skip hooks (--no-verify) unless explicitly requested
- Never force push to main/master
- Avoid `git commit --amend` unless explicitly requested or fixing pre-commit hook changes
- Check authorship before amending: `git log -1 --format='%an %ae'`

### Development Workflow Steps

1. **Before Starting:**
   - Check git status
   - Ensure on correct branch
   - Pull latest changes

2. **During Development:**
   - Make incremental commits
   - Test changes locally
   - Follow coding conventions (see below)

3. **Before Committing:**
   - Run git status to see all changes
   - Run git diff to review changes
   - Review recent commits for message style consistency
   - Do not commit files with secrets (.env, credentials.json, etc.)

4. **After Committing:**
   - Run git status to verify
   - Handle pre-commit hook failures appropriately
   - Push to remote when complete

## Code Conventions & Best Practices

### General Guidelines

1. **Security First:**
   - Never introduce security vulnerabilities (XSS, SQL injection, command injection, etc.)
   - Follow OWASP Top 10 guidelines
   - Immediately fix any insecure code discovered

2. **File Operations:**
   - **ALWAYS** prefer editing existing files over creating new ones
   - Only create new files when absolutely necessary
   - Avoid creating documentation files unless explicitly requested

3. **Code Quality:**
   - Write clean, maintainable code
   - Add comments for complex logic (focus on "why" not "what")
   - Follow language-specific best practices
   - Ensure consistent formatting and style

### Project-Specific Conventions

**To be defined as project develops. Update this section with:**
- Language/framework choices
- Naming conventions
- Directory structure standards
- Testing requirements
- Documentation standards
- Code review processes

## Technology Stack

**To be determined.** This section should be updated once the project type is established.

Potential categories to document:
- Programming languages
- Frameworks/libraries
- Build tools
- Testing frameworks
- CI/CD tools
- Deployment platforms
- Database systems
- External APIs/services

## Common Tasks

### Setting Up Development Environment

```bash
# Clone repository
git clone <repository-url>
cd cat_collar_003

# Checkout development branch
git checkout claude/claude-md-mi868m6xzl1jqyaq-01VBwjP43ECLUeJ2wNdqJsa6

# Install dependencies (update when project type is determined)
# npm install
# pip install -r requirements.txt
# etc.
```

### Running Tests

```bash
# Update this section when testing framework is established
# npm test
# pytest
# cargo test
# etc.
```

### Building the Project

```bash
# Update this section when build process is established
# npm run build
# make
# cargo build
# etc.
```

### Running the Project

```bash
# Update this section when project can be run
# npm start
# python main.py
# cargo run
# etc.
```

## AI Assistant Guidelines

### Tool Usage Preferences

1. **File Operations:**
   - Use `Read` for reading files (not cat/head/tail)
   - Use `Edit` for editing files (not sed/awk)
   - Use `Write` for creating files (not echo/cat with heredoc)
   - Use `Glob` for finding files by pattern (not find/ls)
   - Use `Grep` for searching file contents (not grep/rg commands)

2. **Code Exploration:**
   - Use `Task` tool with `subagent_type=Explore` for codebase exploration
   - Use parallel tool calls for independent operations
   - Use sequential calls only when operations have dependencies

3. **Task Management:**
   - Use `TodoWrite` tool for planning and tracking complex tasks (3+ steps)
   - Mark todos as in_progress before starting work
   - Mark todos as completed immediately after finishing
   - Only ONE task should be in_progress at a time
   - Update task descriptions with both imperative and active forms

### Communication Style

- Be concise and direct
- Use GitHub-flavored markdown
- Avoid emojis unless explicitly requested
- Reference code with `file_path:line_number` format
- Focus on technical accuracy over validation
- Provide objective guidance even when disagreeing

### When to Use TodoWrite

**Use TodoWrite when:**
- Task requires 3+ distinct steps
- Task is non-trivial and complex
- User provides multiple tasks
- User explicitly requests a todo list
- Breaking down a complex feature

**Don't use TodoWrite when:**
- Single straightforward task
- Trivial task with <3 steps
- Purely conversational/informational
- Tracking provides no organizational benefit

### Security & Safety

- Assist with authorized security testing, CTFs, and educational contexts
- Refuse destructive techniques, DoS attacks, mass targeting
- Require clear authorization for dual-use security tools
- Document security considerations in code reviews

## Project-Specific Notes

### Current State Analysis

This repository appears to be a fresh initialization for a project potentially related to cat collar technology or IoT devices (based on the name "cat_collar_003").

**Next Steps for Project Setup:**
1. Define project scope and requirements
2. Choose technology stack
3. Set up project structure
4. Configure build/test tools
5. Establish coding standards
6. Create initial implementation

### Questions to Address

When developing this project, consider:
- What is the primary purpose? (IoT device firmware, mobile app, web dashboard, etc.)
- What hardware/platform will this run on?
- What are the key features and requirements?
- What security/privacy considerations are needed?
- What testing strategy should be employed?

## Resources & References

### Documentation
- GitHub Repository: http://local_proxy@127.0.0.1:62000/git/Jacksonyyds1/cat_collar_003
- README.md: Project overview and user documentation
- CLAUDE.md: This file - for AI assistants

### External Resources
- Git Documentation: https://git-scm.com/doc
- OWASP Top 10: https://owasp.org/www-project-top-ten/
- (Add project-specific resources as needed)

## Maintenance

This file should be updated whenever:
- Project structure changes significantly
- New conventions are established
- Development workflows are modified
- Technology stack is changed or expanded
- New common tasks are identified
- Security requirements are updated

**Last Major Update:** 2025-11-21 - Initial creation
**Maintained by:** AI assistants working on this repository
**Review Frequency:** After significant project changes
