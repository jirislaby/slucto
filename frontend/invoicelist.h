#ifndef INVOICELIST_H
#define INVOICELIST_H

/*
 * Prints invoices with their items to stdout (the former slucto_cli). If @id
 * is not negative, only that invoice is printed, including its total.
 * Returns an exit code.
 */
int listInvoices(long long id = -1);

#endif // INVOICELIST_H
