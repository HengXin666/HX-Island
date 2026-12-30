// `hx-island todo ...`: add, list, tick off and remove the island's todos, and import an .ics calendar.
//   hx-island todo add "写周报" --at 15:00 [--date 2027-01-04 | --daily | --weekly mon,wed,fri]
//   hx-island todo add "每周一三五 20:00 健身"
//   hx-island todo list | done <id> | rm <id> | import <file.ics>
// Writes todos.json (config.json agenda.todos_file); the running island watches it and re-arms by itself
#pragma once

namespace island {

// argv[1] is "todo"; creates its own QCoreApplication
int runTodoCli(int argc, char *argv[]);

} // namespace island
