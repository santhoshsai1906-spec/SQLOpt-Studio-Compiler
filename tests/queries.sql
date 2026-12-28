-- Run each query separately in the current interactive CLI.
SELECT name FROM Students WHERE department = 'CSE';
SELECT name, cgpa FROM Students WHERE cgpa > 8;
SELECT Students.name, Enrollments.grade FROM Students JOIN Enrollments ON Students.id = Enrollments.student_id WHERE Enrollments.grade = 'A';
SELECT department FROM Students GROUP BY department ORDER BY department DESC;
-- Expected semantic error: unknown column
SELECT salary FROM Students;
-- Expected semantic error: type mismatch
SELECT name FROM Students WHERE cgpa = 'high';
